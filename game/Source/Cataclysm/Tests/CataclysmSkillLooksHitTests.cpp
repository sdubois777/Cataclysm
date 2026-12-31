// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/TargetPoint.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestLooks.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * EVERY SKILL WITH A LOOK FOR ITS BLOW, cast at an enemy it strikes and at one that evades, 2026-12-23. A reader found that Subjugate's chains
 * were never drawn and that Extinction burst on an enemy its blow had missed: one kind of fault, which any skill can have. SO THIS GOES OVER THE
 * GAME'S OWN TABLE, and a new weapon is in it by its rows.
 *
 * WHEN A NEW SKILL FAILS HERE, one of three things is so: its blow is not drawn; it needs something before it can strike, which `Needs` gives it;
 * or its `Hit` is not on the enemy, and then `ShownElsewhere` says so with the reason.
 */
namespace CataclysmSkillLooksHitTest
{
	using EMoment = ECataclysmVisualMoment;
	constexpr float M = 100.0f;

	/** Skills whose `Hit` is no blow on an enemy it is cast at. */
	const TMap<FName, FString>& ShownElsewhere()
	{
		static const TMap<FName, FString> Rows = {
			{TEXT("War_All_Aura"), TEXT("the blow is an enchantment's, on the best armored enemy inside; the aura itself strikes nobody")},
			{TEXT("War_Greatsword_Support"), TEXT("the blow is an enchantment's, the echo as War Shout ends; the shout itself strikes nobody")},
			// HELD BY `WhenCarrionCrowsEndsTheFlockStrikesEveryEnemyWithinFiveMetres` instead: on whom the flock strikes, and on nobody farther out.
			{TEXT("Death_Crossbow_Support"), TEXT("the blow is an enchantment's, the whole flock's as it ends; a single crow shows its feathers where it arrives")},
		};
		return Rows;
	}

	/** The worn rows without which a skill strikes nobody. */
	const TMap<FName, TMap<FName, float>>& Needs()
	{
		static const TMap<FName, TMap<FName, float>> Rows = {
			// AN IMP IS SUMMONED WITHOUT A BLOW. Thrown, it bursts where it lands.
			{TEXT("Demonic_Staff_Special"), {{FName(UCataclysmSummonSkill::SummonThrownMetresStat), 12.0f},
											  {FName(UCataclysmSummonSkill::SummonArrivalDamagePercentStat), 100.0f}}},
		};
		return Rows;
	}

	struct FUser
	{
		FUser(UWorld* World, const FString& Weapon, const FString& DamageType)
		{
			ACataclysmPlayerState* const State = World->SpawnActor<ACataclysmPlayerState>();
			APlayerController* const Controller = World->SpawnActor<APlayerController>();
			Character = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
			UCataclysmEquipmentComponent* const Equipment = Character ? Character->GetEquipment() : nullptr;
			if (!State || !Controller || !Equipment)
			{
				return;
			}
			Controller->SetPlayerState(State);
			Controller->Possess(Character);
			State->SetCreationChoice(FName(*Weapon), FName(*DamageType));
			State->SetLevelAndExperience(100, 0);
			System = State->GetCataclysmAbilitySystemComponent();
			if (!System)
			{
				return;
			}
			FCataclysmItem Held;
			Held.Base = FName(*(TEXT("Weapon_") + Weapon));
			Held.DamageTypes = {FName(*DamageType)};
			FCataclysmItem Off, AlsoOff;
			if (Weapon == TEXT("Shield"))
			{
				// A SHIELD ALONE HAS NO DAMAGE OF ITS OWN, and a blow without damage is never evaded: it is worn beside a sword.
				Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon2, Off, AlsoOff);
				Held.Base = TEXT("Weapon_Sword");
			}
			Equipment->EquipInto(Held, ECataclysmGearSlot::Weapon1, Off, AlsoOff);
			Equipment->RefreshAttributes(System);
			for (const FGameplayAttribute& Pool : {UCataclysmVitalAttributeSet::GetMaxManaAttribute(), UCataclysmVitalAttributeSet::GetManaAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 100000.0f);
			}
			for (const FGameplayAttribute& Pool : {UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(),
												   UCataclysmClassResourceAttributeSet::GetClassResourceAttribute()})
			{
				System->SetNumericAttributeBase(Pool, 200.0f);
			}
		}

		void Wears(const TMap<FName, float>& Worn) const
		{
			TMap<FName, FCataclysmStatInputs> Lines;
			for (const TPair<FName, float>& One : Worn)
			{
				FCataclysmStatModifier Row;
				Row.Bucket = ECataclysmStatBucket::Flat;
				Row.Source = ECataclysmModifierSource::Enchantment;
				Row.Value = One.Value;
				Lines.FindOrAdd(One.Key).Modifiers.Add(Row);
			}
			System->SetStatInputs(MoveTemp(Lines));
		}

		UCataclysmSkillTemplate* Learn(FName SkillRow) const
		{
			FCataclysmWeaponSkill Row;
			if (!UCataclysmWeaponSkills::SkillOfRow(UCataclysmWeaponSkills::LoadGeneratedTable(), SkillRow, Row))
			{
				return nullptr;
			}
			const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
				UCataclysmWeaponSkills::TemplateFor(Row.Shape), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Character);
			const FGameplayAbilitySpec* const Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
			UCataclysmSkillTemplate* const Skill = Spec ? Cast<UCataclysmSkillTemplate>(Spec->GetPrimaryInstance()) : nullptr;
			if (Skill)
			{
				UCataclysmWeaponSkills::StampOnto(*Skill, Row);
			}
			return Skill;
		}

		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;
	};

	ACataclysmEnemyCharacter* EnemyAt(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* const Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->AutoPossessAI = EAutoPossessAI::Disabled;
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
			Made->SetHealth(10000000.0f);
			Made->SetAttackDamage(0.0f);
		}
		return Made;
	}

	/** What one cast showed on the enemy it was aimed at. */
	struct FShown
	{
		/** Why nothing was measured, or empty. */
		FString Fault;
		bool bOnTheEnemy = false;
		/** A curse with no blow to evade: whom it is laid on shows it, whatever that one's evasion. */
		bool bIsACurse = false;
		/** Whether the last blow the enemy met was evaded. */
		bool bEvaded = false;
		/** How long the world ran, and whether the skill was used a second time in it. */
		float Seconds = 0.0f;
		bool bUsedTwice = false;
	};

	/**
	 * One cast at an enemy two metres ahead, or as far as a basic attack reaches, until its blow is seen or `Most` seconds are over. A SECOND USE
	 * after `Again` seconds, for a skill whose blow is its second press (Echo's return, a weapon called back).
	 */
	FShown CastOnce(FName SkillRow, bool bEvades, float Most, float Again)
	{
		FShown Result;
		TArray<FString> Parts;
		SkillRow.ToString().ParseIntoArray(Parts, TEXT("_"));
		const FString Weapon = FString::Join(MakeArrayView(Parts).Slice(1, Parts.Num() - 2), TEXT("_"));
		const bool bBasic = Parts.Last() == TEXT("Basic");

		UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedEvasionRoll Rolls(bEvades ? 0.0f : 99.9f);
		FCataclysmSkillVisuals::FScopedTestAnswer Answer(true);
		// A SKILL OF NO WEAPON (an aura) is learned with any.
		const FUser User(World, Weapon == TEXT("All") ? FString(TEXT("Sword")) : Weapon, Parts[0]);
		if (!User.System)
		{
			Result.Fault = TEXT("no user");
			return Result;
		}
		if (const TMap<FName, float>* const Worn = Needs().Find(SkillRow))
		{
			User.Wears(*Worn);
		}
		UCataclysmSkillTemplate* const Skill = bBasic ? nullptr : User.Learn(SkillRow);
		// A BASIC ATTACK OF A SHORT WEAPON REACHES LESS FAR than that (the Dagger's and the Fist's 1.5 metres).
		const float Reach = bBasic ? UCataclysmBasicAttack::ReachCmOf(User.System) : 0.0f;
		// A WIRE IS TRIPPED BY WHO TOUCHES IT, so the enemy stands on the line where it is laid.
		const float WireAt = Skill && Skill->Params.bTrapIsAWire ? Skill->Params.TrapLaidAheadCm : 0.0f;
		// AND A TRAP WHOSE ROW STATES A RADIUS OF ITS OWN GOES OFF FOR WHO IS WITHIN IT: nobody walks here, and without a floor the trap lies at its user's
		// feet. The Impaler's 1.5 m did not reach an enemy at two metres, whose body begins at 152 cm, and its plate waited the whole twelve seconds (the
		// run of 2026-12-30). At two thirds of that radius the enemy is well inside; a radius of three metres or more leaves it where it was.
		const float TrapReachesCm = Skill && Skill->Params.bPlacesTrap && WireAt <= 0.0f ? Skill->Params.TrapTriggerRadiusCm : 0.0f;
		const float StandsAtCm = WireAt > 0.0f ? WireAt
			: Reach > 0.0f ? FMath::Min(Reach, 2.0f * M)
			: TrapReachesCm > 0.0f ? FMath::Min(TrapReachesCm * 2.0f / 3.0f, 2.0f * M)
			: 2.0f * M;
		ACataclysmEnemyCharacter* const Enemy = EnemyAt(World, FVector(StandsAtCm, 0.0f, 0.0f));
		const UCataclysmAbilitySystemComponent* const Its =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Enemy));
		if ((!bBasic && !Skill) || !Its)
		{
			Result.Fault = !bBasic && !Skill ? TEXT("the skill cannot be learned") : TEXT("no enemy");
			return Result;
		}
		Result.bIsACurse = Skill && Skill->IsA<UCataclysmDebuffSkill>();
		// WHAT TAKES A FIRE NEEDS ONE, laid before the enemy evades; and what trades places with a creature of the user's needs that.
		if (Skill && Skill->Params.bConsumeBurn)
		{
			UCataclysmSkillEffects::ApplyBurn(User.Character, Enemy, 100.0f, /*bScalesWithInstigator=*/true, /*bBurnIsDesigned=*/true);
		}
		if (Skill && Skill->Params.MovementMode == ECataclysmMovementMode::Swap && Skill->IsA<UCataclysmMovementSkill>())
		{
			ACataclysmEnemyCharacter* const Mine = EnemyAt(World, FVector(2.0f * M, 1.5f * M, 0.0f));
			if (!Mine || !UCataclysmCommand::Subjugate(User.Character, Mine))
			{
				Result.Fault = TEXT("no creature of the user's");
				return Result;
			}
		}
		if (bEvades && !CataclysmTestLooks::MakeItEvade(Enemy))
		{
			Result.Fault = TEXT("no evasion");
			return Result;
		}
		const auto Use = [&]()
		{
			if (!Skill)
			{
				return UCataclysmBasicAttack::Swing(User.System, Enemy);
			}
			Skill->ClickedTarget = World->SpawnActor<ATargetPoint>(Enemy->GetActorLocation(), FRotator::ZeroRotator);
			if (User.System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle()))
			{
				return true;
			}
			// ONE THAT STILL RUNS TAKES ITS SECOND PRESS AS A PRESS OF ITS KEY (a sword pulled out of the ground).
			FGameplayAbilitySpec* const Spec = Skill->IsActive() ? User.System->FindAbilitySpecFromHandle(Skill->GetCurrentAbilitySpecHandle()) : nullptr;
			if (Spec)
			{
				User.System->AbilitySpecInputReleased(*Spec);
				User.System->AbilitySpecInputPressed(*Spec);
			}
			return Spec != nullptr;
		};
		if (!Use())
		{
			Result.Fault = TEXT("the game refuses its use");
			return Result;
		}
		constexpr float Part = 0.25f;
		while (Result.Seconds < Most && !Result.bOnTheEnemy)
		{
			if (!Result.bUsedTwice && Result.Seconds >= Again)
			{
				Use();
				Result.bUsedTwice = true;
			}
			// A CHARGE THAT IS WALKED searches the way the body went, and the test world's clock moves no body.
			if (Skill && Skill->Params.MovementMode == ECataclysmMovementMode::Charge && Skill->Params.Duration > 0.0f)
			{
				User.Character->SetActorLocation(User.Character->GetActorLocation()
												 + UCataclysmMovementSkill::AdvanceDirectionFor(User.Character) * 0.5f * M);
			}
			CataclysmTestWorld::RunClock(World, Part);
			for (float Flown = 0.0f; Flown < Part; Flown += 0.02f)
			{
				for (TActorIterator<ACataclysmProjectile> It(World); It; ++It)
				{
					It->Step(0.02f);
				}
			}
			Result.Seconds += Part;
			Result.bOnTheEnemy = Answer.Asked.ContainsByPredicate([&](const FCataclysmSkillVisuals::FAsked& One)
			{
				return One.SkillRow == SkillRow && One.Moment == EMoment::Hit && One.Body.Get() == Enemy;
			});
		}
		Result.bEvaded = Its->GetResolvedHitStamp() > 0 && Its->GetLastResolvedHit().bEvaded;
		return Result;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLooksHitTest,
								 "Cataclysm.SkillLooksHit.EverySkillWithALookForItsBlowShowsItOnWhomItStrikesAndNotOnWhoEvades",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmSkillLooksHitTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLooksHitTest;
	TArray<FName> Rows;
	for (const FCataclysmSkillVisual& Visual : FCataclysmSkillVisuals::Table())
	{
		const FString Name(Visual.SkillRow);
		if (Visual.Moment == EMoment::Hit && !Name.EndsWith(TEXT("_Device")) && !Name.EndsWith(TEXT("_AnyStrike")))
		{
			Rows.AddUnique(FName(Name));
		}
	}
	for (const TPair<FName, FString>& Elsewhere : ShownElsewhere())
	{
		TestTrue(*FString::Printf(TEXT("%s, left out here (%s), has such a row"), *Elsewhere.Key.ToString(), *Elsewhere.Value),
				 Rows.Remove(Elsewhere.Key) == 1);
	}

	int32 Evaders = 0;
	int32 Curses = 0;
	for (const FName Row : Rows)
	{
		const FString Name = Row.ToString();
		// AS LONG AS THE LONGEST DELAY OF ANY: a weapon left standing for ten seconds.
		const FShown Struck = CastOnce(Row, /*bEvades=*/false, /*Most=*/12.0f, /*Again=*/5.0f);
		if (!Struck.Fault.IsEmpty())
		{
			AddError(FString::Printf(TEXT("%s: NOT MEASURED: %s"), *Name, *Struck.Fault));
			continue;
		}
		if (!TestTrue(*(Name + TEXT(": **WHOM ITS BLOW LANDS ON SHOWS IT**")), Struck.bOnTheEnemy))
		{
			continue;
		}
		if (Struck.bIsACurse)
		{
			++Curses;
			continue;
		}
		// THE SAME FOR AS LONG AGAIN AS THAT TOOK, with half a second for what comes late.
		const FShown Evader = CastOnce(Row, /*bEvades=*/true, Struck.Seconds + 0.5f, Struck.bUsedTwice ? 5.0f : 1000.0f);
		if (!Evader.Fault.IsEmpty())
		{
			AddError(FString::Printf(TEXT("%s, evaded: NOT MEASURED: %s"), *Name, *Evader.Fault));
			continue;
		}
		Evaders += Evader.bEvaded ? 1 : 0;
		TestFalse(*(Name + TEXT(": **ONE THAT EVADES IT DOES NOT**")), Evader.bOnTheEnemy);
	}
	// THE CONTROLS. A burn that ticks is the last blow of those whose fire is taken, so not every one ends on the evaded blow.
	TestTrue(*FString::Printf(TEXT("control: %d skills were cast"), Rows.Num()), Rows.Num() >= 40);
	TestTrue(*FString::Printf(TEXT("control: %d of them were evaded"), Evaders), Evaders * 2 > Rows.Num() - Curses);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
