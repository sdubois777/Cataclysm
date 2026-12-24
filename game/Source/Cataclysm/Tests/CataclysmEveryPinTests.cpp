// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * EVERY PIN CHECKS IMMUNITY AND CROWD CONTROL RESISTANCE (ruled by the coordinating session 2026-12-18, for
 * consistency): `UCataclysmSkillEffects::ApplyPin` refuses a target that `IsImmuneTo(Target, "Pin")` answers for, and one
 * whose crowd control resistance takes the hold to nothing, and a resistance below that shortens the pin as it shortens
 * a stun, whatever applies the pin. Before, only the root after a stagger asked, so Unyielding (100% crowd control
 * resistance) did not stop Impale or Nail Down, and no resistance shortened a pin. These tests use the two skills whose
 * own pin went through `ApplyForcedMovementTo` with no check.
 *
 * Each skill is used four times, each by its own user at an enemy of its own, 60 m from the last: at a plain enemy (the
 * control: pinned), at one carrying `immune_to_crowd_control` (not pinned), at one with 100 crowd control resistance
 * (not pinned), and at one with 50 (pinned for half the pin's time). At three quarters of the pin's stated time the
 * plain enemy is still pinned and the one with 50 is not. Every enemy must lose health, so a lane that is not pinned was
 * reached by the skill and refused the pin, rather than missed.
 * Each skill's cell and tags are `game/Data/WeaponSkills.csv`'s.
 */
namespace CataclysmEveryPinTest
{
	constexpr float M = 100.0f;
	constexpr float Health = 100000.0f;
	constexpr float LaneApart = 60.0f * M;

	constexpr const TCHAR* ImpaleCell = TEXT("Radius=4; Angle=30; MaxTargets=1; Burn=1; ForcedMovement=Pin; "
											 "ForcedMovementDuration=4; EffectMagnitude=30");
	constexpr const TCHAR* ImpaleTags = TEXT("Item.Weapon.Spear, Element.Demonic, Type.Strike, Type.Melee, Keyword.CC, "
											 "Stat.Offense.Global, Keyword.DoT.Burn, Slot.Heavy");
	constexpr const TCHAR* NailDownCell = TEXT("Mode=Charge; Range=12; Radius=1.5; MaxTargets=1; PassesThroughEnemies=1; Burn=1; Requires=Target; "
											   "ForcedMovement=Pin, Drag; ForcedMovementDuration=3");
	constexpr const TCHAR* NailDownTags = TEXT("Item.Weapon.Spear, Element.Demonic, Type.Strike, Type.Melee, "
											   "Keyword.Charge, Keyword.CC, Keyword.DoT.Burn, Slot.Movement");

	/** The four enemies each skill is used at. */
	enum class EEnemy : uint8
	{
		Plain,
		Immune,
		FullyResistant,
		HalfResistant,
	};

	const TCHAR* NameOf(EEnemy Enemy)
	{
		switch (Enemy)
		{
		case EEnemy::Plain: return TEXT("a plain enemy");
		case EEnemy::Immune: return TEXT("an enemy immune to crowd control");
		case EEnemy::FullyResistant: return TEXT("an enemy with 100 crowd control resistance");
		default: return TEXT("an enemy with 50 crowd control resistance");
		}
	}

	UCataclysmAbilitySystemComponent* SystemOf(const AActor* Actor)
	{
		return Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Actor));
	}

	/** A character on `Team`'s side at `Where`, facing +X, with `Health`, 100 attack damage for a player and a mana pool. */
	ACataclysmEnemyCharacter* BodyAt(UWorld* World, const FVector& Where, ECataclysmTeam Team)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			ACataclysmEnemyCharacter::StaticClass(), Where, FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			Made->SetHealth(Health);
			Made->SetAttackDamage(Team == ECataclysmTeam::Players ? 100.0f : 0.0f);
			if (UAbilitySystemComponent* System = Made->GetAbilitySystemComponent())
			{
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
				System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
			}
		}
		return Made;
	}

	/** The enemy `Kind` at `Where`: its immunity as a flat row, its resistance as the attribute's base. */
	ACataclysmEnemyCharacter* EnemyOfKind(UWorld* World, const FVector& Where, EEnemy Kind)
	{
		ACataclysmEnemyCharacter* Made = BodyAt(World, Where, ECataclysmTeam::Monsters);
		UCataclysmAbilitySystemComponent* System = SystemOf(Made);
		if (!System)
		{
			return Made;
		}
		if (Kind == EEnemy::Immune)
		{
			FCataclysmStatModifier Row;
			Row.Bucket = ECataclysmStatBucket::Flat;
			Row.Source = ECataclysmModifierSource::Enchantment;
			Row.Value = 1.0f;
			TMap<FName, FCataclysmStatInputs> Inputs;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(TEXT("immune_to_crowd_control")));
			Line.Base = 0.0f;
			Line.Modifiers.Add(Row);
			System->SetStatInputs(MoveTemp(Inputs));
		}
		else if (Kind == EEnemy::FullyResistant || Kind == EEnemy::HalfResistant)
		{
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCrowdControlResistanceAttribute(),
											Kind == EEnemy::FullyResistant ? 100.0f : 50.0f);
		}
		return Made;
	}

	/** A skill of class `T` on `Who` in `Slot`, given this cell, these tags and this name, or null. */
	template <typename T>
	T* Grant(const AActor* Who, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags, const TCHAR* Name)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System)
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle =
			System->GiveAbilityInSlot(T::StaticClass(), Slot, /*Level=*/1, const_cast<AActor*>(Who));
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		T* Granted = Spec ? Cast<T>(Spec->GetPrimaryInstance()) : nullptr;
		if (Granted)
		{
			Granted->SkillName = Name;
			Granted->Params = UCataclysmSkillShapes::ParseParams(Cell);
			Granted->SkillTags = UCataclysmSkillShapes::TagsFromCell(Tags);
			Granted->DamagePercentOverride = 100.0f;
			Granted->FervourCostOverride = 0.0f;
		}
		return Granted;
	}

	/** Use `Skill` with `Target` clicked. */
	bool UseAt(const AActor* Who, UCataclysmSkillTemplate* Skill, AActor* Target)
	{
		UCataclysmAbilitySystemComponent* System = SystemOf(Who);
		if (!System || !Skill)
		{
			return false;
		}
		Skill->ClickedTarget = Target;
		return System->TryActivateAbility(Skill->GetCurrentAbilitySpecHandle());
	}

	float LostBy(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute())
				- System->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute())
					  : -1.0f;
	}

	bool Pinned(const AActor* Actor)
	{
		return UCataclysmSkillEffects::HasTag(Actor, UCataclysmSkillEffects::PinnedTag());
	}

	/**
	 * Use the skill `T` four times, each at one kind of enemy `EnemyCm` straight ahead, and check each is struck, only
	 * the plain one and the half-resistant one are pinned, and the half-resistant one for half of `PinSeconds`.
	 */
	template <typename T>
	bool CheckEveryKind(FAutomationTestBase& Test, ECataclysmAbilitySlot Slot, const TCHAR* Cell, const TCHAR* Tags,
						const TCHAR* Name, float EnemyCm, float PinSeconds)
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Test.TestNotNull(TEXT("a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);

		const EEnemy Kinds[] = {EEnemy::Plain, EEnemy::Immune, EEnemy::FullyResistant, EEnemy::HalfResistant};
		for (int32 Lane = 0; Lane < 4; ++Lane)
		{
			const EEnemy Kind = Kinds[Lane];
			const FVector Origin(0.0f, LaneApart * Lane, 0.0f);
			ACataclysmEnemyCharacter* User = BodyAt(World, Origin, ECataclysmTeam::Players);
			ACataclysmEnemyCharacter* Enemy = EnemyOfKind(World, Origin + FVector(EnemyCm, 0.0f, 0.0f), Kind);
			T* Skill = Grant<T>(User, Slot, Cell, Tags, Name);
			if (!Test.TestTrue(*FString::Printf(TEXT("set-up, %s at %s: a user, the enemy and the skill"), Name,
												NameOf(Kind)),
							   User && Enemy && Skill))
			{
				return false;
			}
			if (!Test.TestTrue(*FString::Printf(TEXT("set-up: %s is used at %s"), Name, NameOf(Kind)),
							   UseAt(User, Skill, Enemy)))
			{
				return false;
			}
			constexpr float FirstLook = 0.5f;
			CataclysmTestWorld::RunClock(World, FirstLook, 1.0f / 60.0f);

			Test.AddInfo(FString::Printf(TEXT("%s at %s: lost %.1f, pinned %d"), Name, NameOf(Kind), LostBy(Enemy),
										 Pinned(Enemy) ? 1 : 0));
			Test.TestTrue(*FString::Printf(TEXT("%s strikes %s, so a pin refused is refused rather than missed"), Name,
										   NameOf(Kind)),
						  LostBy(Enemy) > 0.0f);
			const bool bShouldPin = Kind == EEnemy::Plain || Kind == EEnemy::HalfResistant;
			Test.TestEqual(*FString::Printf(TEXT("%s %s %s"), Name, bShouldPin ? TEXT("PINS") : TEXT("DOES NOT PIN"),
											NameOf(Kind)),
						   Pinned(Enemy), bShouldPin);

			// AND FOR HOW LONG: at three quarters of the stated time the full pin still holds and the halved one has ended.
			if (bShouldPin)
			{
				CataclysmTestWorld::RunClock(World, 0.75f * PinSeconds - FirstLook, 1.0f / 60.0f);
				const bool bHalved = Kind == EEnemy::HalfResistant;
				Test.AddInfo(FString::Printf(TEXT("%s at %s: pinned %d at %.2f s of a %.1f s pin"), Name, NameOf(Kind),
											 Pinned(Enemy) ? 1 : 0, 0.75f * PinSeconds, PinSeconds));
				Test.TestEqual(*FString::Printf(TEXT("%s %s at three quarters of its %.1f s"), Name,
												bHalved ? TEXT("HAS LET GO OF AN ENEMY WITH 50 RESISTANCE, PINNED FOR HALF")
														: TEXT("STILL PINS A PLAIN ENEMY"),
												PinSeconds),
							   Pinned(Enemy), !bHalved);
			}
		}
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmImpaleChecksImmunityTest,
	"Cataclysm.EveryPin.ImpalePinsAPlainEnemyNotOneImmuneOrFullyResistantAndOneHalfResistantForHalfTheTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Impale (Demonic Spear Heavy), its enemy 2 m ahead inside its 4 m, 30 degree reach. */
bool FCataclysmImpaleChecksImmunityTest::RunTest(const FString&)
{
	using namespace CataclysmEveryPinTest;
	return CheckEveryKind<UCataclysmStrikeSkill>(*this, ECataclysmAbilitySlot::Heavy, ImpaleCell, ImpaleTags,
												 TEXT("Impale"), 2.0f * M, /*PinSeconds=*/4.0f);
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmNailDownChecksImmunityTest,
	"Cataclysm.EveryPin.NailDownPinsAPlainEnemyNotOneImmuneOrFullyResistantAndOneHalfResistantForHalfTheTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Nail Down (Demonic Spear Movement), used at its enemy 6 m ahead inside its 12 m charge. */
bool FCataclysmNailDownChecksImmunityTest::RunTest(const FString&)
{
	using namespace CataclysmEveryPinTest;
	return CheckEveryKind<UCataclysmMovementSkill>(*this, ECataclysmAbilitySlot::Movement, NailDownCell, NailDownTags,
												   TEXT("Nail Down"), 6.0f * M, /*PinSeconds=*/3.0f);
}

#endif // WITH_DEV_AUTOMATION_TESTS
