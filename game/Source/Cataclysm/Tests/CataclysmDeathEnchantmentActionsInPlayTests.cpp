// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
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
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"

/**
 * THE DEATH SKILL ENCHANTMENTS' THREE NEW ACTIONS, PLAYED. Pull request #3169 added Reaping Arc's line, Carrion
 * Crows' smite on `skill_end` and Grave Shroud's Necrosis payout on `skill_end`, and its tests read the rows; these
 * play them. Each wearer is a possessed player wearing the real enchantment on a helm through the equipment's own
 * equip, using the real skill from the generated table, so the event is the one the game raises: `hit_dealt` from a
 * landed sweep, `skill_end` from a skill whose own timer ran out. And Seismic Slam's own passive row
 * (`Berserker_twoh_012`), the first row to use the line, which no test had played.
 *
 * Helper types and functions are named after the subject, so no unity build meets two of one name.
 */
namespace CataclysmDeathActionsInPlayTest
{
	constexpr float DeathActionsInPlayMetre = 100.0f;

	const TCHAR* const DeathActionsInPlayReapingArcLine = TEXT("Positive_Your_Reaping_Arc_also_cleaves_a_line_17_meters_s");
	const TCHAR* const DeathActionsInPlayCarrionCrows = TEXT("Positive_When_Carrion_Crows_ends_the_flock_strikes_every");
	const TCHAR* const DeathActionsInPlayGraveShroud = TEXT("Positive_When_Grave_Shroud_ends_every_Necrosis_you_have");
	const TCHAR* const DeathActionsInPlayNoDrawback = TEXT("Negative_Can_t_use_a_basic_attack");

	FGameplayTag DeathActionsInPlayTag(const TCHAR* Name)
	{
		return FGameplayTag::RequestGameplayTag(FName(Name), /*ErrorIfNotFound=*/false);
	}

	/** A possessed level 100 player, its equipment and its ability system, standing at the origin facing +X. */
	struct FDeathActionsInPlayPlayer
	{
		FDeathActionsInPlayPlayer(UWorld* World, const TCHAR* Weapon, const TCHAR* DamageType)
		{
			State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			if (!State || !Controller || !Character)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(Weapon), FName(DamageType));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			Equipment = Character->GetEquipment();
		}
		bool IsUsable() const { return State && Character && System && Equipment; }

		/** Put a weapon of this base and damage type in the first weapon slot, through the component's own equip. */
		bool Wield(FAutomationTestBase& Test, const TCHAR* Base, const TCHAR* DamageType) const
		{
			FCataclysmItem Item;
			Item.Base = FName(Base);
			Item.GearLevel = 0;
			Item.DamageTypes = {FName(DamageType)};
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			const ECataclysmEquipResult Result =
				Equipment->EquipInto(Item, ECataclysmGearSlot::Weapon1, Removed, AlsoRemoved);
			return Test.TestTrue(*FString::Printf(TEXT("set-up: %s goes on"), Base),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}

		/** Wear a helm carrying this real benefit beside a drawback with no effect, and refresh. */
		bool WearHelmCarrying(FAutomationTestBase& Test, const TCHAR* Benefit) const
		{
			FCataclysmItem Helm;
			Helm.Base = FName(TEXT("Head_Helm"));
			FCataclysmRolledEnchantment Rolled;
			Rolled.Positive = FName(Benefit);
			Rolled.Negative = FName(DeathActionsInPlayNoDrawback);
			Helm.Enchantments.Add(Rolled);
			Helm.EnchantmentCount = 1;
			FCataclysmItem Removed;
			FCataclysmItem AlsoRemoved;
			ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;
			const ECataclysmEquipResult Result = Equipment->Equip(Helm, Removed, AlsoRemoved, Slot);
			Equipment->RefreshAttributes(System);
			return Test.TestTrue(TEXT("set-up: the helm carrying the enchantment goes on"),
								 Result == ECataclysmEquipResult::Equipped || Result == ECataclysmEquipResult::Swapped);
		}

		/** Enough mana for any skill, written after the refresh that would set it back. */
		void FillMana() const
		{
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 100000.0f);
			System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 100000.0f);
		}

		/** The pool actions handed over whose event is `Event`. */
		TArray<FCataclysmPoolAction> ActionsOn(const TCHAR* Event) const
		{
			TArray<FCataclysmPoolAction> Found;
			for (const FCataclysmPoolAction& Action : System->GetPoolActions())
			{
				if (Action.Event == FName(Event))
				{
					Found.Add(Action);
				}
			}
			return Found;
		}

		/** The real Death skill of this name, granted in its designed slot at level 100 and stamped as a weapon's grant
		 *  stamps it, or null. */
		template <typename T>
		T* GrantDeathSkill(const TCHAR* Name) const
		{
			for (const FCataclysmWeaponSkill& Row : UCataclysmWeaponSkills::SkillsOfDamageType(
					 UCataclysmWeaponSkills::LoadGeneratedTable(), TEXT("Death")))
			{
				if (Row.Name != Name)
				{
					continue;
				}
				const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
					T::StaticClass(), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
				FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
				T* Instance = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
				if (Instance)
				{
					UCataclysmWeaponSkills::StampOnto(*Instance, Row);
				}
				return Instance;
			}
			return nullptr;
		}

		bool Activate(UGameplayAbility* Ability) const
		{
			return Ability && System->TryActivateAbility(Ability->GetCurrentAbilitySpecHandle(),
														 /*bAllowRemoteActivation=*/false);
		}

		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
		UCataclysmEquipmentComponent* Equipment = nullptr;
	};

	/** A creature on the monsters' side at (X, Y) metres, with no defences, no attack and 100,000 health. */
	ACataclysmEnemyCharacter* DeathActionsInPlayCreatureAt(UWorld* World, float X, float Y)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(X * DeathActionsInPlayMetre, Y * DeathActionsInPlayMetre, 0.0f), FRotator::ZeroRotator);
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

	float DeathActionsInPlayLost(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? 100000.0f - System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	/** The running effects on `Actor` granting `Granted`. */
	TArray<FActiveGameplayEffectHandle> DeathActionsInPlayRunning(const AActor* Actor, const FGameplayTag& Granted)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetActiveEffects(
							FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Granted)))
					  : TArray<FActiveGameplayEffectHandle>();
	}

	/** A damage over time of ten a tick for `Seconds`, in `Instigator`'s name, unscaled. */
	bool DeathActionsInPlayTenATick(AActor* Instigator, AActor* Target, const FGameplayTag& Granted, float Seconds)
	{
		return UCataclysmSkillEffects::ApplyDamageOverTime(Instigator, Target, /*DamagePerTick=*/10.0f, Seconds, Granted,
														   /*bScalesWithInstigator=*/false);
	}
}

#define CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmDeathActionsInPlayReapingArcLineTest,
	"Cataclysm.DeathEnchantmentActionsInPlay.ReapingArcsLineTakesHalfTheSweepsFirstHitOnceASwingAlongSeventeenMetres")
{
	using namespace CataclysmDeathActionsInPlayTest;
	// "Your Reaping Arc also cleaves a line 17 meters straight ahead, dealing 50% of the damage the sweep's first hit
	// dealt", WORN. A possessed player wielding a Death Spear sweeps Reaping Arc, 7 metres deep and 120 degrees wide,
	// over two creatures beside the line, each off its 2 metre width; a third stands on the line 10 metres ahead, past the
	// sweep, and a fourth 20 metres ahead, past the line's 17. The critical strike roll is pinned so nothing is critical.
	//
	// ONE LINE A SWING, WHEN THE SWEEP STRIKES TWO: the row hangs on `first_hit_of_an_attack`, raised once a swing on its
	// first landed blow, so the creature on the line takes half of one hit and not half of each. AND ONE LINE FOR EACH
	// SWING: a second sweep at the same instant lays a second line. Until 2026-12-18 the row hung on `hit_dealt` with a
	// half-second wait standing in for "once a swing", and that second sweep laid none. THE CONTROLS: the creature beside
	// the line takes the sweep's hit and no more, and the one beyond 17 metres takes nothing.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);

	FDeathActionsInPlayPlayer Reaper(World, TEXT("Spear"), TEXT("Death"));
	if (!TestTrue(TEXT("set-up: a possessed player with equipment"), Reaper.IsUsable())
		|| !Reaper.Wield(*this, TEXT("Weapon_Spear"), TEXT("Death"))
		|| !Reaper.WearHelmCarrying(*this, DeathActionsInPlayReapingArcLine))
	{
		return false;
	}
	const TArray<FCataclysmPoolAction> Lines = Reaper.ActionsOn(TEXT("first_hit_of_an_attack"));
	if (!TestEqual(TEXT("set-up: the helm hands over one action on an attack's first hit"), Lines.Num(), 1)
		|| !TestTrue(TEXT("set-up: a line sized by the hit"), Lines[0].Nearby == ECataclysmNearbyAction::SmiteLineByHit))
	{
		return false;
	}
	UCataclysmStrikeSkill* Arc = Reaper.GrantDeathSkill<UCataclysmStrikeSkill>(TEXT("Reaping Arc"));
	if (!TestNotNull(TEXT("set-up: Reaping Arc is granted from the generated table"), Arc))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Beside = DeathActionsInPlayCreatureAt(World, 2.5f, 1.8f);
	ACataclysmEnemyCharacter* AlsoBeside = DeathActionsInPlayCreatureAt(World, 3.0f, -3.0f);
	ACataclysmEnemyCharacter* OnTheLine = DeathActionsInPlayCreatureAt(World, 10.0f, 0.0f);
	ACataclysmEnemyCharacter* PastTheLine = DeathActionsInPlayCreatureAt(World, 20.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: four creatures"), Beside && AlsoBeside && OnTheLine && PastTheLine))
	{
		return false;
	}

	if (!TestEqual(TEXT("the sweep strikes the two beside the line"), Arc->SwingOnce(), 2))
	{
		return false;
	}
	const float OneHit = DeathActionsInPlayLost(Beside);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the sweep's hit took %.2f"), OneHit), OneHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: the other one beside the line takes the same hit and no line"),
			  DeathActionsInPlayLost(AlsoBeside), OneHit, 0.5f);
	TestEqual(TEXT("the creature on the line 10 metres ahead takes half of one hit, not half of each"),
			  DeathActionsInPlayLost(OnTheLine), 0.5f * OneHit, 0.5f);
	TestEqual(TEXT("control: the creature 20 metres ahead, past 17, takes nothing"),
			  DeathActionsInPlayLost(PastTheLine), 0.0f, 0.01f);

	const float OnTheLineAfterOne = DeathActionsInPlayLost(OnTheLine);
	TestEqual(TEXT("a second sweep at the same instant strikes both again"), Arc->SwingOnce(), 2);
	TestEqual(TEXT("and lays a second line: half of one more hit, not half of each"), DeathActionsInPlayLost(OnTheLine),
			  OnTheLineAfterOne + 0.5f * OneHit, 0.5f);
	TestEqual(TEXT("control: and still nothing reaches past 17 metres"), DeathActionsInPlayLost(PastTheLine), 0.0f,
			  0.01f);
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmDeathActionsInPlayCarrionCrowsTest,
	"Cataclysm.DeathEnchantmentActionsInPlay.WhenCarrionCrowsEndsTheFlockStrikesEveryEnemyWithinFiveMetres")
{
	using namespace CataclysmDeathActionsInPlayTest;
	// "When Carrion Crows ends, the flock strikes every enemy within 5 meters for 60%-100% weapon damage", WORN, so at
	// the top of its range. A possessed player wielding a Death Crossbow looses the crows; nothing is critical, so no
	// crow dives while they run. Their own 8 second timer ends them and the game raises `skill_end`: the creature 3
	// metres off takes a 100% blow, worth what the same blow takes from a reference creature. THE CONTROLS: nothing is
	// struck at 7.8 seconds, while they still run; and the creature 7 metres off is never struck.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);
	FCataclysmSkillVisuals::FScopedTestAnswer Looks(true);
	const auto ShownOn = [&Looks](const AActor* Struck)
	{
		return Looks.Asked.FilterByPredicate([Struck](const FCataclysmSkillVisuals::FAsked& One)
		{
			return One.SkillRow == FName(TEXT("Death_Crossbow_Support")) && One.Moment == ECataclysmVisualMoment::Hit && One.Body.Get() == Struck;
		}).Num();
	};

	FDeathActionsInPlayPlayer Crowkeeper(World, TEXT("Crossbow"), TEXT("Death"));
	if (!TestTrue(TEXT("set-up: a possessed player with equipment"), Crowkeeper.IsUsable())
		|| !Crowkeeper.Wield(*this, TEXT("Weapon_Crossbow"), TEXT("Death"))
		|| !Crowkeeper.WearHelmCarrying(*this, DeathActionsInPlayCarrionCrows))
	{
		return false;
	}
	Crowkeeper.FillMana();
	const TArray<FCataclysmPoolAction> Ends = Crowkeeper.ActionsOn(TEXT("skill_end"));
	if (!TestEqual(TEXT("set-up: the helm hands over one action on a skill ending"), Ends.Num(), 1)
		|| !TestTrue(TEXT("set-up: a smite"), Ends[0].Nearby == ECataclysmNearbyAction::Smite)
		|| !TestEqual(TEXT("set-up: at the top of its range, 100%"), Ends[0].Percent, 100.0f, 0.001f))
	{
		return false;
	}
	UCataclysmSelfBuffSkill* Crows = Crowkeeper.GrantDeathSkill<UCataclysmSelfBuffSkill>(TEXT("Carrion Crows"));
	if (!TestNotNull(TEXT("set-up: Carrion Crows is granted from the generated table"), Crows))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Within = DeathActionsInPlayCreatureAt(World, 3.0f, 0.0f);
	ACataclysmEnemyCharacter* Beyond = DeathActionsInPlayCreatureAt(World, 7.0f, 0.0f);
	ACataclysmEnemyCharacter* Reference = DeathActionsInPlayCreatureAt(World, 0.0f, -50.0f);
	if (!TestTrue(TEXT("set-up: three creatures"), Within && Beyond && Reference))
	{
		return false;
	}

	if (!TestTrue(TEXT("the crows are loosed"), Crowkeeper.Activate(Crows)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 7.8f);
	TestTrue(TEXT("control: at 7.8 seconds the crows still run"), Crows->IsActive());
	TestEqual(TEXT("control: and nothing has been struck"), DeathActionsInPlayLost(Within), 0.0f, 0.01f);
	TestEqual(TEXT("control: nor does anybody show a blow"), ShownOn(Within), 0);

	CataclysmTestWorld::RunClock(World, 0.4f);
	if (!TestFalse(TEXT("at 8 seconds they end on their own timer"), Crows->IsActive()))
	{
		return false;
	}
	UCataclysmSkillEffects::ApplyHit(Crowkeeper.Character, Reference, 100.0f);
	const float FullBlow = DeathActionsInPlayLost(Reference);
	TestTrue(TEXT("set-up: a 100% blow takes health from the reference"), FullBlow > 0.0f);
	TestEqual(TEXT("the flock strikes the creature 3 metres off for 100% weapon damage"),
			  DeathActionsInPlayLost(Within), FullBlow, 0.5f);
	TestEqual(TEXT("control: the creature 7 metres off is not struck"), DeathActionsInPlayLost(Beyond), 0.0f, 0.01f);
	TestEqual(TEXT("**WHOM THE FLOCK STRIKES SHOWS IT**"), ShownOn(Within), 1);
	TestEqual(TEXT("**AND THE ONE IT DOES NOT REACH DOES NOT**"), ShownOn(Beyond), 0);
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmDeathActionsInPlayGraveShroudTest,
	"Cataclysm.DeathEnchantmentActionsInPlay.WhenGraveShroudEndsNecrosisWithinFiveMetresPaysOutAndEndsAndPoisonRunsOn")
{
	using namespace CataclysmDeathActionsInPlayTest;
	// "When Grave Shroud ends, every Necrosis you have on enemies within 5 meters deals its remaining damage at once",
	// WORN. A possessed player wielding a Death Dagger has a Necrosis and a poison of ten a tick on a creature 4.6 metres
	// off, past the shroud's own 4 metre reach so the shroud lays nothing on it, and a Necrosis on one 6 metres off. Half
	// a second later it wraps itself in the shroud, whose own 6 second timer ends it between ticks and the game raises
	// `skill_end`: the near Necrosis pays what it had left and ends. THE CONTROLS: the poison on the same creature runs
	// on, since the row names Necrosis; the Necrosis 6 metres off runs on and pays nothing; and before the end, the near
	// Necrosis still runs.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);
	const FGameplayTag Necrosis = DeathActionsInPlayTag(TEXT("Keyword.DoT.Necrosis"));
	const FGameplayTag Poison = DeathActionsInPlayTag(TEXT("Keyword.DoT.Poison"));
	if (!TestTrue(TEXT("set-up: the Necrosis and poison tags exist"), Necrosis.IsValid() && Poison.IsValid()))
	{
		return false;
	}

	FDeathActionsInPlayPlayer Shrouded(World, TEXT("Dagger"), TEXT("Death"));
	if (!TestTrue(TEXT("set-up: a possessed player with equipment"), Shrouded.IsUsable())
		|| !Shrouded.Wield(*this, TEXT("Weapon_Dagger"), TEXT("Death"))
		|| !Shrouded.WearHelmCarrying(*this, DeathActionsInPlayGraveShroud))
	{
		return false;
	}
	Shrouded.FillMana();
	const TArray<FCataclysmPoolAction> Ends = Shrouded.ActionsOn(TEXT("skill_end"));
	if (!TestEqual(TEXT("set-up: the helm hands over one action on a skill ending"), Ends.Num(), 1)
		|| !TestTrue(TEXT("set-up: the remaining damage of what is nearby"),
					 Ends[0].RemainingDamage == ECataclysmRemainingDamage::Nearby)
		|| !TestTrue(TEXT("set-up: of Necrosis only"), Ends[0].Ailment == Necrosis))
	{
		return false;
	}
	UCataclysmAuraSkill* Shroud = Shrouded.GrantDeathSkill<UCataclysmAuraSkill>(TEXT("Grave Shroud"));
	if (!TestNotNull(TEXT("set-up: Grave Shroud is granted from the generated table"), Shroud))
	{
		return false;
	}

	ACataclysmEnemyCharacter* Near = DeathActionsInPlayCreatureAt(World, 4.6f, 0.0f);
	ACataclysmEnemyCharacter* Far = DeathActionsInPlayCreatureAt(World, 6.0f, 0.0f);
	if (!TestTrue(TEXT("set-up: two creatures"), Near && Far)
		|| !TestTrue(TEXT("set-up: the player lays Necrosis on the near creature"),
					 DeathActionsInPlayTenATick(Shrouded.Character, Near, Necrosis, 20.0f))
		|| !TestTrue(TEXT("set-up: and poison"), DeathActionsInPlayTenATick(Shrouded.Character, Near, Poison, 20.0f))
		|| !TestTrue(TEXT("set-up: and Necrosis on the far one"),
					 DeathActionsInPlayTenATick(Shrouded.Character, Far, Necrosis, 20.0f)))
	{
		return false;
	}

	CataclysmTestWorld::RunClock(World, 0.5f);
	if (!TestTrue(TEXT("the shroud goes up"), Shrouded.Activate(Shroud)))
	{
		return false;
	}
	CataclysmTestWorld::RunClock(World, 5.8f);
	if (!TestTrue(TEXT("control: 5.8 seconds in, the shroud still runs"), Shroud->IsActive())
		|| !TestEqual(TEXT("control: and the near creature carries one Necrosis, its own and none of the shroud's"),
					  DeathActionsInPlayRunning(Near, Necrosis).Num(), 1))
	{
		return false;
	}
	const float Left = UCataclysmSkillEffects::RemainingDamageOverTime(
		UCataclysmTargeting::AbilitySystemOf(Near), DeathActionsInPlayRunning(Near, Necrosis)[0]);
	const float NearBefore = DeathActionsInPlayLost(Near);
	const float FarBefore = DeathActionsInPlayLost(Far);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the near Necrosis has %.2f left"), Left), Left > 0.0f))
	{
		return false;
	}

	CataclysmTestWorld::RunClock(World, 0.4f);
	if (!TestFalse(TEXT("6.2 seconds in, it has ended on its own timer"), Shroud->IsActive()))
	{
		return false;
	}
	TestEqual(TEXT("the near Necrosis pays what it had left at once"), DeathActionsInPlayLost(Near) - NearBefore, Left,
			  0.5f);
	TestEqual(TEXT("and ends"), DeathActionsInPlayRunning(Near, Necrosis).Num(), 0);
	TestEqual(TEXT("control: the poison on the same creature runs on"), DeathActionsInPlayRunning(Near, Poison).Num(),
			  1);
	TestEqual(TEXT("control: the Necrosis 6 metres off runs on"), DeathActionsInPlayRunning(Far, Necrosis).Num(), 1);
	TestEqual(TEXT("control: and pays nothing"), DeathActionsInPlayLost(Far), FarBefore, 0.01f);
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmDeathActionsInPlaySeismicSlamTest,
	"Cataclysm.DeathEnchantmentActionsInPlay.SeismicSlamsShockwaveRunsEightMetresAtThirtyPercentOfAFullFervourHit")
{
	using namespace CataclysmDeathActionsInPlayTest;
	// `Berserker_twoh_012` Seismic Slam, its own row, one point: "When you attack at maximum Fervour, the shockwave from
	// the attack travels along the ground dealing 30% per point of the hit's damage to all enemies in a line." The row is
	// the line `smite_line_by_hit` on `first_hit_of_an_attack` (moved from `first_hit_dealt` on 2026-12-18: the owner,
	// "yes, every attack at max fervour"), 8 metres, wielding two hands and attacking at full Fervour. A
	// possessed War player wielding a Greataxe swings a 3 metre melee strike over a creature beside the line; one stands on
	// the line 6 metres ahead, past the swing, and one 10 metres ahead, past the line's 8. At full Fervour the one on the
	// line takes 30% of the hit. THE CONTROLS: the one past 8 metres takes nothing; and the same swing in a fresh world at
	// half Fervour lays no line. AND A SECOND SWING ON THE SAME CREATURE, the pool set again first, lays a second line: 30%
	// of both hits at full Fervour, nothing at half.
	struct FSeismicSlamCase
	{
		bool bUsable = false;
		int32 Struck = 0;
		float Hit = 0.0f;
		float OnTheLine = 0.0f;
		float PastTheLine = 0.0f;
		float HitAfterTwo = 0.0f;
		float OnTheLineAfterTwo = 0.0f;
	};
	const auto Swing = [this](bool bAtFullFervour) -> FSeismicSlamCase
	{
		FSeismicSlamCase Case;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Case;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);

		FDeathActionsInPlayPlayer Berserker(World, TEXT("Greataxe"), TEXT("War"));
		if (!Berserker.IsUsable() || !Berserker.Wield(*this, TEXT("Weapon_Greataxe"), TEXT("War")))
		{
			return Case;
		}
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(TEXT("Berserker_twoh_012")), 1);
		Berserker.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Berserker.Equipment->RefreshAttributes(Berserker.System);
		const TArray<FCataclysmPoolAction> Slams = Berserker.ActionsOn(TEXT("first_hit_of_an_attack"));
		if (!TestEqual(TEXT("set-up: Seismic Slam hands over one action on an attack's first hit"), Slams.Num(), 1)
			|| !TestTrue(TEXT("set-up: a line sized by the hit"),
						 Slams[0].Nearby == ECataclysmNearbyAction::SmiteLineByHit)
			|| !TestEqual(TEXT("set-up: 30% for its one point"), Slams[0].Percent, 30.0f, 0.001f)
			|| !TestEqual(TEXT("set-up: 8 metres long"), Slams[0].EventValue, 8.0f, 0.001f))
		{
			return Case;
		}

		const float Most = Berserker.System->GetNumericAttribute(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
		if (!TestTrue(TEXT("set-up: the War player has a Fervour bar"), Most > 0.0f))
		{
			return Case;
		}
		Berserker.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
												  bAtFullFervour ? Most : 0.5f * Most);

		const FGameplayAbilitySpecHandle Handle = Berserker.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Berserker.Character);
		FGameplayAbilitySpec* Spec = Berserker.System->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!TestNotNull(TEXT("set-up: a melee strike is granted"), Strike))
		{
			return Case;
		}
		Strike->SkillName = TEXT("Test Slam");
		Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=120"));
		Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
		Strike->DamagePercentOverride = 100.0f;

		ACataclysmEnemyCharacter* Beside = DeathActionsInPlayCreatureAt(World, 1.5f, 2.0f);
		ACataclysmEnemyCharacter* OnTheLine = DeathActionsInPlayCreatureAt(World, 6.0f, 0.0f);
		ACataclysmEnemyCharacter* PastTheLine = DeathActionsInPlayCreatureAt(World, 10.0f, 0.0f);
		if (!TestTrue(TEXT("set-up: three creatures"), Beside && OnTheLine && PastTheLine))
		{
			return Case;
		}
		Case.Struck = Strike->SwingOnce();
		Case.Hit = DeathActionsInPlayLost(Beside);
		Case.OnTheLine = DeathActionsInPlayLost(OnTheLine);
		Case.PastTheLine = DeathActionsInPlayLost(PastTheLine);
		Berserker.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
												  bAtFullFervour ? Most : 0.5f * Most);
		Strike->SwingOnce();
		Case.HitAfterTwo = DeathActionsInPlayLost(Beside);
		Case.OnTheLineAfterTwo = DeathActionsInPlayLost(OnTheLine);
		Case.bUsable = true;
		return Case;
	};

	const FSeismicSlamCase Half = Swing(/*bAtFullFervour=*/false);
	if (!TestTrue(TEXT("set-up: the half Fervour case ran"), Half.bUsable)
		|| !TestEqual(TEXT("control: at half Fervour the swing strikes the one beside the line"), Half.Struck, 1)
		|| !TestTrue(TEXT("control: and takes health from it"), Half.Hit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: at half Fervour no shockwave reaches the line"), Half.OnTheLine, 0.0f, 0.01f);
	TestEqual(TEXT("control: nor from a second swing at half Fervour"), Half.OnTheLineAfterTwo, 0.0f, 0.01f);

	const FSeismicSlamCase Full = Swing(/*bAtFullFervour=*/true);
	if (!TestTrue(TEXT("set-up: the full Fervour case ran"), Full.bUsable)
		|| !TestEqual(TEXT("at full Fervour the swing strikes the one beside the line"), Full.Struck, 1)
		|| !TestTrue(TEXT("set-up: and takes health from it"), Full.Hit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the shockwave takes 30% of the hit from the one on the line 6 metres ahead"), Full.OnTheLine,
			  0.3f * Full.Hit, 0.5f);
	TestEqual(TEXT("control: and nothing from the one 10 metres ahead, past 8"), Full.PastTheLine, 0.0f, 0.01f);
	if (TestTrue(TEXT("set-up: the second swing at full Fervour takes health from the same creature again"),
				 Full.HitAfterTwo > Full.Hit + 1.0f))
	{
		TestEqual(TEXT("the second swing on the same creature lays a second line: 30% of both hits"),
				  Full.OnTheLineAfterTwo, 0.3f * Full.HitAfterTwo, 1.0f);
	}
	return true;
}

namespace CataclysmFirstHitOfAnAttackTest
{
	using namespace CataclysmDeathActionsInPlayTest;

	/** What a creature on the line, and the creature beside it the swings strike, lost. */
	struct FLineWaves
	{
		bool bUsable = false;
		int32 StruckByTheFirstSwing = 0;
		float FirstSwingsHit = 0.0f;
		float AllSwingsHit = 0.0f;
		float LineAfterTheFirstSwing = 0.0f;
		float LineAfterAllSwings = 0.0f;
	};

	/**
	 * A possessed War player wielding a Greataxe, holding Seismic Slam's row written BY HAND on `Event`: a line 8
	 * metres ahead, 2 wide, of 30% of the hit, while the attack began at full Fervour, with no trigger cooldown. It swings
	 * a 3 metre melee strike `Swings` times over a creature beside the line (two, one each side, with `bTwoBeside`), with
	 * the Fervour pool set full or half before each swing. One creature stands on the line 6 metres ahead, past the swing.
	 * No workbook row is read, so this measures the event and not the data.
	 *
	 * WITH `bAnswerHitDealtWithABlow`, A SECOND HAND-BUILT ROW answers `hit_dealt` with a blow of its own on the struck
	 * creature (`strike_target`, 50% of attack damage), which comes back through `OnSomethingWasHit` while `hit_dealt` is
	 * still being acted on. And with no swings at all (`Swings` 0), one such blow is dealt to the creature beside the line
	 * outside any attack, as the row deals it, AND THE LINE ROW THEN HAS NO CONDITION: "the attack began at full Fervour"
	 * is false outside any attack, so with it the line could not fire whether or not the event was raised.
	 */
	FLineWaves SwingBesideTheLine(FAutomationTestBase& Test, const TCHAR* Event, bool bAtFullFervour, int32 Swings,
								  bool bTwoBeside, bool bAnswerHitDealtWithABlow = false)
	{
		FLineWaves Out;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Out;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);

		FDeathActionsInPlayPlayer Berserker(World, TEXT("Greataxe"), TEXT("War"));
		if (!Berserker.IsUsable() || !Berserker.Wield(Test, TEXT("Weapon_Greataxe"), TEXT("War")))
		{
			return Out;
		}
		Berserker.Equipment->RefreshAttributes(Berserker.System);

		FCataclysmPoolAction Line;
		Line.Event = FName(Event);
		Line.Pool = FName(UCataclysmAbilitySystemComponent::SmiteLineByHitAction);
		Line.Nearby = ECataclysmNearbyAction::SmiteLineByHit;
		Line.Percent = 30.0f;
		Line.EventValue = 8.0f;
		Line.Condition = Swings == 0 ? ECataclysmStatCondition::Always : ECataclysmStatCondition::AttackAtFullFervour;
		Line.TriggerCooldownSeconds = 0.0f;
		Line.TriggerKey = FName(*FString::Printf(TEXT("Test_line_by_hit:%s"), Event));
		TArray<FCataclysmPoolAction> Rows{Line};
		if (bAnswerHitDealtWithABlow)
		{
			FCataclysmPoolAction Answer;
			Answer.Event = FName(TEXT("hit_dealt"));
			Answer.Pool = FName(UCataclysmAbilitySystemComponent::StrikeTargetAction);
			Answer.bStrikeTarget = true;
			Answer.Percent = 50.0f;
			Answer.TriggerCooldownSeconds = 0.0f;
			Answer.TriggerKey = FName(TEXT("Test_strike_target:hit_dealt"));
			Rows.Add(Answer);
		}
		Berserker.System->SetPoolActions(MoveTemp(Rows));

		const float Most = Berserker.System->GetNumericAttribute(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
		if (!Test.TestTrue(TEXT("set-up: the War player has a Fervour bar"), Most > 0.0f))
		{
			return Out;
		}

		const FGameplayAbilitySpecHandle Handle = Berserker.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Berserker.Character);
		FGameplayAbilitySpec* Spec = Berserker.System->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestNotNull(TEXT("set-up: a melee strike is granted"), Strike))
		{
			return Out;
		}
		Strike->SkillName = TEXT("Test Slam");
		Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=120"));
		Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
		Strike->DamagePercentOverride = 100.0f;

		ACataclysmEnemyCharacter* Beside = DeathActionsInPlayCreatureAt(World, 1.5f, 2.0f);
		ACataclysmEnemyCharacter* OtherSide = bTwoBeside ? DeathActionsInPlayCreatureAt(World, 1.5f, -2.0f) : nullptr;
		ACataclysmEnemyCharacter* OnTheLine = DeathActionsInPlayCreatureAt(World, 6.0f, 0.0f);
		if (!Test.TestTrue(TEXT("set-up: the creatures stand"), Beside && OnTheLine && (OtherSide || !bTwoBeside)))
		{
			return Out;
		}
		if (Swings == 0)
		{
			// THE ROW'S OWN BLOW, OUTSIDE ANY ATTACK, delivered as `strike_target` delivers it.
			FCataclysmHitDelivery AsTheRowDealsIt;
			AsTheRowDealsIt.bCannotBeEvaded = true;
			AsTheRowDealsIt.bIsARowsAnswerToAnEvent = true;
			Berserker.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													  bAtFullFervour ? Most : 0.5f * Most);
			UCataclysmSkillEffects::ApplyHit(Berserker.Character, Beside, 50.0f, FGameplayTagContainer(),
											 AsTheRowDealsIt);
		}
		for (int32 Swing = 0; Swing < Swings; ++Swing)
		{
			Berserker.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
													  bAtFullFervour ? Most : 0.5f * Most);
			const int32 Struck = Strike->SwingOnce();
			if (Swing == 0)
			{
				Out.StruckByTheFirstSwing = Struck;
				Out.FirstSwingsHit = DeathActionsInPlayLost(Beside);
				Out.LineAfterTheFirstSwing = DeathActionsInPlayLost(OnTheLine);
			}
		}
		Out.AllSwingsHit = DeathActionsInPlayLost(Beside);
		Out.LineAfterAllSwings = DeathActionsInPlayLost(OnTheLine);
		Out.bUsable = true;
		return Out;
	}
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmFirstHitOfAnAttackTwoAttacksTest,
	"Cataclysm.FirstHitOfAnAttack.TwoAttacksAtFullFervourOnTheSameCreatureSendTwoWavesAndOneBelowFullSendsNone")
{
	using namespace CataclysmFirstHitOfAnAttackTest;
	// SEISMIC SLAM, RULED 2026-12-18: "yes, every attack at max fervour". `first_hit_of_an_attack` is raised once per
	// attack on its first landed blow, whatever was struck before, so two swings on the same creature send two waves.
	// THE CONTROL IS THE EVENT THE ROW USED, `first_hit_dealt`: the first blow on each creature, so the second swing on
	// the same creature sent none. And a swing begun at half Fervour sends none, by the row's condition.
	const FLineWaves Twice = SwingBesideTheLine(*this, TEXT("first_hit_of_an_attack"), /*bAtFullFervour=*/true,
												/*Swings=*/2, /*bTwoBeside=*/false);
	if (!TestTrue(TEXT("set-up: two swings ran"), Twice.bUsable)
		|| !TestEqual(TEXT("set-up: the first swing strikes the creature beside the line"), Twice.StruckByTheFirstSwing, 1)
		|| !TestTrue(TEXT("set-up: and takes health from it"), Twice.FirstSwingsHit > 0.0f)
		|| !TestTrue(TEXT("set-up: and the second swing takes health from it again"),
					 Twice.AllSwingsHit > Twice.FirstSwingsHit + 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("the first swing's wave takes 30% of its hit from the creature on the line"),
			  Twice.LineAfterTheFirstSwing, 0.3f * Twice.FirstSwingsHit, 0.5f);
	TestEqual(TEXT("and the second swing sends a second wave: 30% of both hits"),
			  Twice.LineAfterAllSwings, 0.3f * Twice.AllSwingsHit, 1.0f);

	const FLineWaves OldEvent = SwingBesideTheLine(*this, TEXT("first_hit_dealt"), /*bAtFullFervour=*/true,
												   /*Swings=*/2, /*bTwoBeside=*/false);
	if (TestTrue(TEXT("set-up: the control's two swings ran"), OldEvent.bUsable)
		&& TestTrue(TEXT("set-up: and both took health"), OldEvent.AllSwingsHit > OldEvent.FirstSwingsHit + 1.0f))
	{
		TestEqual(TEXT("control: on first_hit_dealt the second swing on the same creature sends no wave"),
				  OldEvent.LineAfterAllSwings, 0.3f * OldEvent.FirstSwingsHit, 0.5f);
	}

	const FLineWaves Half = SwingBesideTheLine(*this, TEXT("first_hit_of_an_attack"), /*bAtFullFervour=*/false,
											   /*Swings=*/1, /*bTwoBeside=*/false);
	if (TestTrue(TEXT("set-up: the half Fervour swing ran"), Half.bUsable)
		&& TestTrue(TEXT("set-up: and took health from the creature beside the line"), Half.FirstSwingsHit > 0.0f))
	{
		TestEqual(TEXT("a swing begun at half Fervour sends no wave"), Half.LineAfterAllSwings, 0.0f, 0.01f);
	}
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmFirstHitOfAnAttackSweepTest,
	"Cataclysm.FirstHitOfAnAttack.ASweepStrikingTwoEnemiesSendsOneWaveWhereHitDealtSendsTwo")
{
	using namespace CataclysmFirstHitOfAnAttackTest;
	// ONCE PER ATTACK, NOT ONCE PER ENEMY: a sweep striking two creatures sends one wave of 30% of one hit. THE CONTROL IS
	// `hit_dealt` WITH NO TRIGGER COOLDOWN, which the four line enchantments held to one a swing with a 0.5 second wait:
	// it sends a wave for each creature struck. The two creatures have no armour and no crit is rolled, so both hits
	// take the same.
	const FLineWaves Sweep = SwingBesideTheLine(*this, TEXT("first_hit_of_an_attack"), /*bAtFullFervour=*/true,
												/*Swings=*/1, /*bTwoBeside=*/true);
	if (!TestTrue(TEXT("set-up: the sweep ran"), Sweep.bUsable)
		|| !TestEqual(TEXT("set-up: the sweep strikes both creatures beside the line"), Sweep.StruckByTheFirstSwing, 2)
		|| !TestTrue(TEXT("set-up: and takes health"), Sweep.FirstSwingsHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("one wave: the creature on the line loses 30% of one hit"), Sweep.LineAfterAllSwings,
			  0.3f * Sweep.FirstSwingsHit, 0.5f);

	const FLineWaves EveryHit = SwingBesideTheLine(*this, TEXT("hit_dealt"), /*bAtFullFervour=*/true,
												   /*Swings=*/1, /*bTwoBeside=*/true);
	if (TestTrue(TEXT("set-up: the control's sweep ran"), EveryHit.bUsable)
		&& TestEqual(TEXT("set-up: and struck both creatures"), EveryHit.StruckByTheFirstSwing, 2))
	{
		TestEqual(TEXT("control: on hit_dealt with no wait the same sweep sends two waves"), EveryHit.LineAfterAllSwings,
				  0.6f * EveryHit.FirstSwingsHit, 0.5f);
	}
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmFirstHitOfAnAttackAnswerBlowTest,
	"Cataclysm.FirstHitOfAnAttack.ARowsBlowAnsweringTheHitLeavesTheAttacksOneWaveSizedByTheAttacksOwnBlow")
{
	using namespace CataclysmFirstHitOfAnAttackTest;
	// THE FLAG IS TAKEN BEFORE `hit_dealt` IS RAISED. A row answering `hit_dealt` with a blow of its own on the struck
	// creature deals that blow while `hit_dealt` is still being acted on, and the blow comes back through
	// `OnSomethingWasHit`. Taken after `hit_dealt`, that blow would take the attack's flag first, and the event it would
	// then raise is dropped (`ActOnEvent` acts at depth one), so the attack would send no wave at all. So: with the
	// answering row worn, one swing sends ONE wave, sized by the attack's own blow, which is the same world's swing without
	// the row. THE CONTROLS: the answering row's blow did land; and that blow alone, outside any attack, sends no wave.
	const FLineWaves Plain = SwingBesideTheLine(*this, TEXT("first_hit_of_an_attack"), /*bAtFullFervour=*/true,
												/*Swings=*/1, /*bTwoBeside=*/false);
	if (!TestTrue(TEXT("set-up: the swing without the answering row ran"), Plain.bUsable)
		|| !TestEqual(TEXT("set-up: it strikes the creature beside the line"), Plain.StruckByTheFirstSwing, 1)
		|| !TestTrue(TEXT("set-up: and takes health from it"), Plain.FirstSwingsHit > 0.0f))
	{
		return false;
	}
	const FLineWaves Answered = SwingBesideTheLine(*this, TEXT("first_hit_of_an_attack"), /*bAtFullFervour=*/true,
												   /*Swings=*/1, /*bTwoBeside=*/false,
												   /*bAnswerHitDealtWithABlow=*/true);
	if (!TestTrue(TEXT("set-up: the swing with the answering row ran"), Answered.bUsable)
		|| !TestTrue(TEXT("control: the answering row's blow landed on the struck creature as well"),
					 Answered.FirstSwingsHit > Plain.FirstSwingsHit + 1.0f))
	{
		return false;
	}
	TestEqual(TEXT("one wave, of 30% of the attack's own blow and not of the row's"), Answered.LineAfterAllSwings,
			  0.3f * Plain.FirstSwingsHit, 0.5f);

	const FLineWaves Lone = SwingBesideTheLine(*this, TEXT("first_hit_of_an_attack"), /*bAtFullFervour=*/true,
											   /*Swings=*/0, /*bTwoBeside=*/false, /*bAnswerHitDealtWithABlow=*/true);
	if (TestTrue(TEXT("set-up: the lone blow ran"), Lone.bUsable)
		&& TestTrue(TEXT("set-up: and took health from the creature beside the line"), Lone.AllSwingsHit > 0.0f))
	{
		TestEqual(TEXT("control: the row's blow alone, outside any attack, sends no wave"), Lone.LineAfterAllSwings,
				  0.0f, 0.01f);
	}
	return true;
}

namespace CataclysmFirstHitOfAnAttackTest
{
	/** What one sweep took from each creature, and what the blow dealt before it took. */
	struct FRefusedSweep
	{
		bool bUsable = false;
		float BeforeTook = 0.0f;
		float NearTook = 0.0f;
		float FarTook = 0.0f;
		float LineTook = 0.0f;
	};

	/**
	 * The War player of `SwingBesideTheLine`, with Seismic Slam's row written by hand on `first_hit_of_an_attack`, AND
	 * THE DRAWBACK "Your first hit against each enemy deals no damage" GIVEN BY HAND at `Refused` (1 worn, 0 not). The
	 * stat line is written wholesale in both cases, so the two lanes differ in that one value alone. One sweep of the
	 * 3 metre, 120 degree strike at full Fervour over a creature 2.4 metres off to the right; and, with `bFarStruckBefore`,
	 * over a second creature 3 metres off to the left that one blow of the player's has struck before the swing. THE
	 * NEARER IS TAKEN FIRST (`FindEnemiesInCone` returns the nearest first), so its refused blow is dealt before the
	 * other's. One creature stands on the line 6 metres ahead, past the swing.
	 */
	FRefusedSweep SweepWithTheFirstHitRefused(FAutomationTestBase& Test, float Refused, bool bFarStruckBefore)
	{
		FRefusedSweep Out;
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Out;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);

		FDeathActionsInPlayPlayer Berserker(World, TEXT("Greataxe"), TEXT("War"));
		if (!Berserker.IsUsable() || !Berserker.Wield(Test, TEXT("Weapon_Greataxe"), TEXT("War")))
		{
			return Out;
		}
		Berserker.Equipment->RefreshAttributes(Berserker.System);
		TMap<FName, FCataclysmStatInputs> Inputs;
		FCataclysmStatModifier Worn;
		Worn.Bucket = ECataclysmStatBucket::Flat;
		Worn.Source = ECataclysmModifierSource::Enchantment;
		Worn.Value = Refused;
		FCataclysmStatInputs& FirstHit = Inputs.FindOrAdd(FName(UCataclysmSkillEffects::FirstHitDealsNoDamageStat));
		FirstHit.Base = 0.0f;
		FirstHit.Modifiers.Add(Worn);
		Berserker.System->SetStatInputs(MoveTemp(Inputs));

		FCataclysmPoolAction Line;
		Line.Event = FName(TEXT("first_hit_of_an_attack"));
		Line.Pool = FName(UCataclysmAbilitySystemComponent::SmiteLineByHitAction);
		Line.Nearby = ECataclysmNearbyAction::SmiteLineByHit;
		Line.Percent = 30.0f;
		Line.EventValue = 8.0f;
		Line.Condition = ECataclysmStatCondition::AttackAtFullFervour;
		Line.TriggerCooldownSeconds = 0.0f;
		Line.TriggerKey = FName(TEXT("Test_line_by_hit:refused_first_hit"));
		Berserker.System->SetPoolActions(TArray<FCataclysmPoolAction>{Line});

		const float Most = Berserker.System->GetNumericAttribute(
			UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute());
		const FGameplayAbilitySpecHandle Handle = Berserker.System->GiveAbilityInSlot(
			UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Berserker.Character);
		FGameplayAbilitySpec* Spec = Berserker.System->FindAbilitySpecFromHandle(Handle);
		UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (!Test.TestTrue(TEXT("set-up: the War player has a Fervour bar"), Most > 0.0f)
			|| !Test.TestNotNull(TEXT("set-up: a melee strike is granted"), Strike))
		{
			return Out;
		}
		Strike->SkillName = TEXT("Test Slam");
		Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=120"));
		Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
		Strike->DamagePercentOverride = 100.0f;

		ACataclysmEnemyCharacter* Near = DeathActionsInPlayCreatureAt(World, 1.4f, -2.0f);
		ACataclysmEnemyCharacter* Far = bFarStruckBefore ? DeathActionsInPlayCreatureAt(World, 2.2f, 2.0f) : nullptr;
		ACataclysmEnemyCharacter* OnTheLine = DeathActionsInPlayCreatureAt(World, 6.0f, 0.0f);
		if (!Test.TestTrue(TEXT("set-up: the creatures stand"), Near && OnTheLine && (Far || !bFarStruckBefore)))
		{
			return Out;
		}
		if (Far)
		{
			// THE PLAYER'S BLOW BEFORE THE SWING, outside any attack: with the drawback worn it is refused and marks the
			// creature struck, so the swing's blow on it is not its first.
			FCataclysmHitDelivery Plain;
			Plain.bCannotBeEvaded = true;
			UCataclysmSkillEffects::ApplyHit(Berserker.Character, Far, 50.0f, FGameplayTagContainer(), Plain);
			Out.BeforeTook = DeathActionsInPlayLost(Far);
		}
		Berserker.System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), Most);
		Strike->SwingOnce();
		Out.NearTook = DeathActionsInPlayLost(Near);
		Out.FarTook = Far ? DeathActionsInPlayLost(Far) - Out.BeforeTook : 0.0f;
		Out.LineTook = DeathActionsInPlayLost(OnTheLine);
		Out.bUsable = true;
		return Out;
	}
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmFirstHitOfAnAttackRefusedFirstHitTest,
	"Cataclysm.FirstHitOfAnAttack.AFirstHitTheDrawbackRefusesLeavesTheAttacksWaveToItsNextBlowThatLands")
{
	using namespace CataclysmFirstHitOfAnAttackTest;
	// TWO FEATURES MEET HERE, ruled by the coordinating session on 2026-12-18: a blow refused by "Your first hit against
	// each enemy deals no damage" is not a hit, so it does not take the attack's first landed blow. It is refused in
	// `UCataclysmSkillEffects::ApplyHit` before any damage is written, so it is never announced and never reaches
	// `OnSomethingWasHit`, where the flag is taken. A sweep whose first blow is refused and whose second lands sends one
	// wave, sized by the blow that landed. THE CONTROLS: an attack whose only blow is refused sends none, since nothing
	// landed; and the same lone swing without the drawback takes health and sends its wave.
	const FRefusedSweep Worn = SweepWithTheFirstHitRefused(*this, /*Refused=*/1.0f, /*bFarStruckBefore=*/true);
	if (!TestTrue(TEXT("set-up: the sweep with the drawback worn ran"), Worn.bUsable)
		|| !TestEqual(TEXT("set-up: the blow before the swing was refused: it took nothing"), Worn.BeforeTook, 0.0f, 0.01f)
		|| !TestEqual(TEXT("the sweep's first blow, on the nearer and fresh creature, is refused: it takes nothing"),
					  Worn.NearTook, 0.0f, 0.01f)
		|| !TestTrue(TEXT("set-up: the sweep's blow on the creature struck before lands"), Worn.FarTook > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("one wave, sized by the blow that landed: the creature on the line loses 30% of it"), Worn.LineTook,
			  0.3f * Worn.FarTook, 0.5f);

	const FRefusedSweep Alone = SweepWithTheFirstHitRefused(*this, /*Refused=*/1.0f, /*bFarStruckBefore=*/false);
	if (TestTrue(TEXT("set-up: the lone swing with the drawback worn ran"), Alone.bUsable)
		&& TestEqual(TEXT("set-up: its only blow is refused"), Alone.NearTook, 0.0f, 0.01f))
	{
		TestEqual(TEXT("control: an attack whose only blow is refused sends no wave"), Alone.LineTook, 0.0f, 0.01f);
	}

	const FRefusedSweep Plain = SweepWithTheFirstHitRefused(*this, /*Refused=*/0.0f, /*bFarStruckBefore=*/false);
	if (TestTrue(TEXT("set-up: the lone swing without the drawback ran"), Plain.bUsable)
		&& TestTrue(TEXT("control: without the drawback the same swing takes health"), Plain.NearTook > 0.0f))
	{
		TestEqual(TEXT("control: and sends its wave, 30% of the hit"), Plain.LineTook, 0.3f * Plain.NearTook, 0.5f);
	}
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmDeathActionsInPlaySlashingReapingArcTest,
	"Cataclysm.DeathEnchantmentActionsInPlay.ReapingArcsLineFromASlashingWeaponIsStillHalfTheHitTheWeaponsBonusCountedOnce")
{
	using namespace CataclysmDeathActionsInPlayTest;
	// THE SAME LINE, FROM A SLASHING WEAPON. The design's table of sub-types: "Slashing | 10% more damage vs. HP", read
	// from the attacker's weapon. A possessed player wielding a Death Greataxe, which is Slashing, sweeps Reaping Arc over
	// one creature beside the line; one stands on the line 10 metres ahead. The sweep's hit already holds the 10%, so the
	// line, half of what that hit took from health, must not meet it again: it is exactly half. THE CONTROL: the same
	// player's plain direct blow of 100 takes 110 from a reference creature, so the bonus is live for this wearer.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);

	FDeathActionsInPlayPlayer Reaper(World, TEXT("Greataxe"), TEXT("Death"));
	if (!TestTrue(TEXT("set-up: a possessed player with equipment"), Reaper.IsUsable())
		|| !Reaper.Wield(*this, TEXT("Weapon_Greataxe"), TEXT("Death"))
		|| !Reaper.WearHelmCarrying(*this, DeathActionsInPlayReapingArcLine))
	{
		return false;
	}
	UCataclysmStrikeSkill* Arc = Reaper.GrantDeathSkill<UCataclysmStrikeSkill>(TEXT("Reaping Arc"));
	ACataclysmEnemyCharacter* Beside = DeathActionsInPlayCreatureAt(World, 3.0f, 2.0f);
	ACataclysmEnemyCharacter* OnTheLine = DeathActionsInPlayCreatureAt(World, 10.0f, 0.0f);
	ACataclysmEnemyCharacter* Reference = DeathActionsInPlayCreatureAt(World, 0.0f, -50.0f);
	if (!TestNotNull(TEXT("set-up: Reaping Arc is granted from the generated table"), Arc)
		|| !TestTrue(TEXT("set-up: three creatures"), Beside && OnTheLine && Reference))
	{
		return false;
	}

	UCataclysmSkillEffects::ApplyDirectDamage(Reaper.Character, Reference, 100.0f);
	if (!TestEqual(TEXT("control: a plain direct blow of 100 from the Slashing wearer takes 110"),
				   DeathActionsInPlayLost(Reference), 110.0f, 0.5f))
	{
		return false;
	}

	if (!TestEqual(TEXT("the sweep strikes the one beside the line"), Arc->SwingOnce(), 1))
	{
		return false;
	}
	const float OneHit = DeathActionsInPlayLost(Beside);
	if (!TestTrue(*FString::Printf(TEXT("set-up: the sweep's hit took %.2f"), OneHit), OneHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the line takes exactly half the hit, the weapon's 10% not counted a second time"),
			  DeathActionsInPlayLost(OnTheLine), 0.5f * OneHit, 0.5f);
	return true;
}

CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST(FCataclysmDeathActionsInPlayRagnarokShockwaveTest,
	"Cataclysm.DeathEnchantmentActionsInPlay.RagnaroksShockwaveFromAGreataxeIsHalfTheHitTheWeaponsBonusCountedOnce")
{
	using namespace CataclysmDeathActionsInPlayTest;
	// THE SMITE SIZED BY A HIT, from a Slashing weapon. `Berserker_capstone_200` Ragnarok's option 1, one point: in
	// Wrath, each hit dealt sends a shockwave of 50% of what it took from health at every enemy within 6 metres, the
	// struck one included. A possessed War player wielding a Greataxe, held in Wrath, swings a 3 metre melee strike over
	// one creature 2 metres ahead; another stands 4 metres behind, out of the swing and inside the shockwave, and a third
	// 8 metres behind, past it. The creature behind takes half the hit, and the struck one the hit and half again, so
	// three times as much: the weapon's 10% is in the hit and not met a second time. THE CONTROLS: the creature 8 metres
	// off takes nothing; and the same player's plain direct blow of 100 takes 110 from a reference creature.
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(99.0f);

	FDeathActionsInPlayPlayer Berserker(World, TEXT("Greataxe"), TEXT("War"));
	if (!TestTrue(TEXT("set-up: a possessed player with equipment"), Berserker.IsUsable())
		|| !Berserker.Wield(*this, TEXT("Weapon_Greataxe"), TEXT("War")))
	{
		return false;
	}
	FCataclysmPassiveAllocation Allocation;
	Allocation.Add(FName(TEXT("Berserker_capstone_200")), 1);
	Allocation.SetChosenOption(FName(TEXT("Berserker_capstone_200")), 1);
	Berserker.State->SetPassiveAllocation(Allocation, TArray<FName>());
	Berserker.Equipment->RefreshAttributes(Berserker.System);
	TArray<FCataclysmPoolAction> Shockwaves;
	for (const FCataclysmPoolAction& Action : Berserker.ActionsOn(TEXT("hit_dealt")))
	{
		if (Action.Nearby == ECataclysmNearbyAction::SmiteByHit)
		{
			Shockwaves.Add(Action);
		}
	}
	if (!TestEqual(TEXT("set-up: Ragnarok hands over one smite sized by a hit"), Shockwaves.Num(), 1)
		|| !TestEqual(TEXT("set-up: 50%"), Shockwaves[0].Percent, 50.0f, 0.001f)
		|| !TestEqual(TEXT("set-up: within 6 metres"), Shockwaves[0].EventValue, 6.0f, 0.001f))
	{
		return false;
	}
	// A FULL POOL FIRST, because an empty pool ends Wrath.
	Berserker.System->SetNumericAttributeBase(
		UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(),
		Berserker.System->GetNumericAttribute(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute()));
	Berserker.System->SetBerserkerState(ECataclysmBerserkerState::Wrath);

	const FGameplayAbilitySpecHandle Handle = Berserker.System->GiveAbilityInSlot(
		UCataclysmStrikeSkill::StaticClass(), ECataclysmAbilitySlot::Heavy, /*Level=*/100, Berserker.Character);
	FGameplayAbilitySpec* Spec = Berserker.System->FindAbilitySpecFromHandle(Handle);
	UCataclysmStrikeSkill* Strike = Spec ? Cast<UCataclysmStrikeSkill>(Spec->GetPrimaryInstance()) : nullptr;
	if (!TestNotNull(TEXT("set-up: a melee strike is granted"), Strike))
	{
		return false;
	}
	Strike->SkillName = TEXT("Test Strike");
	Strike->Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=3; Angle=120"));
	Strike->SkillTags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.Melee, Type.Strike"));
	Strike->DamagePercentOverride = 100.0f;

	ACataclysmEnemyCharacter* Struck = DeathActionsInPlayCreatureAt(World, 2.0f, 0.0f);
	ACataclysmEnemyCharacter* Behind = DeathActionsInPlayCreatureAt(World, -4.0f, 0.0f);
	ACataclysmEnemyCharacter* PastIt = DeathActionsInPlayCreatureAt(World, -8.0f, 0.0f);
	ACataclysmEnemyCharacter* Reference = DeathActionsInPlayCreatureAt(World, 0.0f, -50.0f);
	if (!TestTrue(TEXT("set-up: four creatures"), Struck && Behind && PastIt && Reference))
	{
		return false;
	}

	if (!TestEqual(TEXT("the swing strikes the one ahead"), Strike->SwingOnce(), 1))
	{
		return false;
	}
	const float HalfHit = DeathActionsInPlayLost(Behind);
	if (!TestTrue(*FString::Printf(TEXT("the shockwave reaches the one 4 metres behind, for %.2f"), HalfHit),
				  HalfHit > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("the struck one takes the hit and the shockwave, three times what the one behind takes"),
			  DeathActionsInPlayLost(Struck), 3.0f * HalfHit, 0.5f);
	TestEqual(TEXT("control: the one 8 metres off takes nothing"), DeathActionsInPlayLost(PastIt), 0.0f, 0.01f);

	// LAST, because a plain direct blow from the wearer raises `hit_dealt` too; the shockwave's quarter second, started
	// by the swing, refuses it, and nothing is read after it.
	UCataclysmSkillEffects::ApplyDirectDamage(Berserker.Character, Reference, 100.0f);
	TestEqual(TEXT("control: a plain direct blow of 100 from the Slashing wearer takes 110"),
			  DeathActionsInPlayLost(Reference), 110.0f, 0.5f);
	return true;
}

#undef CATACLYSM_DEATH_ACTIONS_IN_PLAY_TEST

#endif // WITH_AUTOMATION_TESTS
