// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmRuntimeEffect.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "GameplayTagsManager.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Character/CataclysmPassiveTree.h"
#include "Data/CataclysmDataRows.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmItem.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * A skill's damage that is not its own direct hit earns it experience and grows with its level. Issue #2764, slice 2a,
 * accepted by the coordinating session on 2026-11-19, with the owner's ruling of the same day on flat figures: "Yes,
 * they scale too (Recommended)".
 *
 * WHAT IS CHECKED HERE, through the functions every such effect is laid by, so no gadget, trap, zone or axe has to be
 * built: a skill's burn carries the skill's row on its effect, every tick credits it, and its tick is sized by the
 * skill's level; a burn laid with only a carried row, the skill object gone, is credited and sized the same way; the
 * basic attack's burn and an unscaled burn laid with no skill (a spread copy's shape) carry no row; Void Splinter from a
 * skill is credited and not sized, being a share of health; a blow whose skill object has gone is sized and credited by
 * the row it carries (a gadget's or a trap's late shot, a buried axe's leap); a blow cast in the player's name is
 * credited (F1); and a kill by a skill's burn pays the skill.
 *
 * Registered under `Cataclysm.SkillLevelSources.`, which no other group's name begins with.
 */
namespace CataclysmSkillLevelSourcesTest
{
	using Levels = UCataclysmSkillLevels;

	const FName SourcesMoltenCleave(TEXT("Demonic_Greataxe_Heavy")); // the starting Greataxe's Heavy

	struct FSourcesPlayer
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UAbilitySystemComponent* Abilities = nullptr;

		bool IsUsable() const { return World && State && Character && Abilities; }
	};

	/** The world, the player possessed, and its Greataxe's skills granted, as the skill level tests make it. */
	FSourcesPlayer MakeSourcesPlayer()
	{
		FSourcesPlayer Out;
		Out.World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!Out.World)
		{
			return Out;
		}
		Out.State = Out.World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = Out.World->SpawnActor<APlayerController>();
		Out.Character = Out.World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (Out.State && Controller && Out.Character)
		{
			Controller->SetPlayerState(Out.State);
			Controller->Possess(Out.Character);
			Out.Abilities = Out.Character->GetAbilitySystemComponent();
		}
		return Out;
	}

	/** The player's skill template whose row is `Row`, or null. */
	const UCataclysmSkillTemplate* SourcesSkillOfRow(UAbilitySystemComponent* Abilities, FName Row)
	{
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/** The player's basic attack, or null. */
	const UCataclysmSkillTemplate* SourcesBasicAttackOf(UAbilitySystemComponent* Abilities)
	{
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->GetDesignedSlot() == ECataclysmAbilitySlot::BasicAttack)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/** A creature to lay effects on, apart from the others, at its default figures. */
	ACataclysmEnemyCharacter* SourcesCreature(UWorld* World, float X)
	{
		return World->SpawnActor<ACataclysmEnemyCharacter>(FVector(X, 0.0f, 0.0f), FRotator::ZeroRotator);
	}

	/** The running effect on `Creature` granting `Tag`, or null. */
	const FActiveGameplayEffect* SourcesRunning(ACataclysmEnemyCharacter* Creature, const FGameplayTag& Tag)
	{
		UAbilitySystemComponent* System = Creature ? Creature->GetAbilitySystemComponent() : nullptr;
		if (!System)
		{
			return nullptr;
		}
		const TArray<FActiveGameplayEffectHandle> Handles = System->GetActiveEffects(
			FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag)));
		return Handles.Num() > 0 ? System->GetActiveGameplayEffect(Handles[0]) : nullptr;
	}

	/** The row a running effect credits each tick to: None when it carries none. */
	FName SourcesRowOf(const FActiveGameplayEffect* Running)
	{
		const UCataclysmRuntimeEffect* Laid = Running ? Cast<UCataclysmRuntimeEffect>(Running->Spec.Def.Get()) : nullptr;
		return Laid ? Laid->SkillRowToCredit : NAME_None;
	}

	/** A running damage over time's figure a tick, before the struck creature's defences: -1 when there is none. */
	float SourcesPerTickOf(const FActiveGameplayEffect* Running)
	{
		const UGameplayEffect* Def = Running ? Running->Spec.Def.Get() : nullptr;
		if (!Def)
		{
			return -1.0f;
		}
		for (const FGameplayModifierInfo& Modifier : Def->Modifiers)
		{
			float Figure = 0.0f;
			if (Modifier.Attribute == UCataclysmVitalAttributeSet::GetDamageAttribute()
				&& Modifier.ModifierMagnitude.GetStaticMagnitudeIfPossible(1.0f, Figure))
			{
				return Figure;
			}
		}
		return -1.0f;
	}

	/** The health `Row` has removed from `Creature`: 0 when none. */
	float SourcesCreditedTo(const ACataclysmEnemyCharacter* Creature, FName Row)
	{
		const float* Held = Creature->GetHealthRemovedBySkill().Find(Row);
		return Held ? *Held : 0.0f;
	}
}

// `using namespace` inside each test, never at file scope: a unity build concatenates this file with others.

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesBurnTest,
	"Cataclysm.SkillLevelSources.ASkillsBurnIsCreditedToItAndSizedByItsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A burn Molten Cleave lays carries Molten Cleave's row on its effect, so each tick credits the skill; and its tick is
 * sized by the skill's level, read once when it is laid: level 3's is 1.0567 squared times level 1's (the owner's ruling
 * of 2026-11-19). The figures are the effects' own, before the creature's defences, so nothing but the level differs.
 */
bool FCataclysmSkillLevelSourcesBurnTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesMoltenCleave) : nullptr;
	ACataclysmEnemyCharacter* AtOne = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	ACataclysmEnemyCharacter* AtThree = Player.World ? SourcesCreature(Player.World, 600.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Molten Cleave, and two creatures"), Heavy && AtOne && AtThree))
	{
		return false;
	}
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	Player.State->SetLevelAndExperience(4, 0);

	const bool bLaidAtOne = UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, AtOne, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Heavy);
	Player.State->SetSkillExperience(SourcesMoltenCleave, Levels::ExperienceToReach(3));
	const int32 LevelThen = Player.State->SkillLevelOf(SourcesMoltenCleave);
	const bool bLaidAtThree = UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, AtThree, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Heavy);
	const float TickAtOne = SourcesPerTickOf(SourcesRunning(AtOne, Burn));
	const float TickAtThree = SourcesPerTickOf(SourcesRunning(AtThree, Burn));
	const FName RowAtOne = SourcesRowOf(SourcesRunning(AtOne, Burn));
	CataclysmTestWorld::RunClock(Player.World, 3.5f);
	const float Credited = SourcesCreditedTo(AtOne, SourcesMoltenCleave);

	AddInfo(FString::Printf(TEXT("SKILL BURN: tick at level 1 %.4f, at level %d %.4f (x%.4f); row %s; credited %.3f"),
							TickAtOne, LevelThen, TickAtThree, TickAtOne > 0.0f ? TickAtThree / TickAtOne : 0.0f,
							*RowAtOne.ToString(), Credited));
	TestTrue(TEXT("set-up: both burns were laid and have a tick"), bLaidAtOne && bLaidAtThree && TickAtOne > 0.0f);
	TestEqual(TEXT("set-up: the skill stood at level 3 for the second"), LevelThen, 3);
	TestEqual(TEXT("THE BURN CARRIES MOLTEN CLEAVE'S ROW"), RowAtOne, SourcesMoltenCleave);
	TestEqual(TEXT("LEVEL 3'S TICK IS 1.0567 SQUARED TIMES LEVEL 1'S"), TickAtThree / TickAtOne,
			  static_cast<float>(Levels::DamageFactor(3)), 1.0e-4f);
	TestTrue(TEXT("AND ITS TICKS CREDITED MOLTEN CLEAVE"), Credited > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesCarriedRowTest,
	"Cataclysm.SkillLevelSources.ABurnLaidWithACarriedRowIsCreditedAndSized",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A burn laid with no skill object and Molten Cleave's row handed in -- a projectile's, a buried axe's or a trap's
 * share's, laid after a one-use grant was removed -- carries the row and is sized at the skill's level, against a burn
 * laid with neither, which carries none and keeps its figure.
 */
bool FCataclysmSkillLevelSourcesCarriedRowTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	ACataclysmEnemyCharacter* Carried = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	ACataclysmEnemyCharacter* Neither = Player.World ? SourcesCreature(Player.World, 600.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player and two creatures"), Player.IsUsable() && Carried && Neither))
	{
		return false;
	}
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	Player.State->SetLevelAndExperience(4, 0);
	Player.State->SetSkillExperience(SourcesMoltenCleave, Levels::ExperienceToReach(3));

	UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Carried, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, /*Skill=*/nullptr, /*DamageType=*/NAME_None,
		/*bIsConvertedDamage=*/false, /*SkillTagsWithNoSkill=*/nullptr, /*SkillRowWithNoSkill=*/SourcesMoltenCleave);
	UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Neither, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/true);
	const float TickCarried = SourcesPerTickOf(SourcesRunning(Carried, Burn));
	const float TickNeither = SourcesPerTickOf(SourcesRunning(Neither, Burn));
	const FName RowCarried = SourcesRowOf(SourcesRunning(Carried, Burn));
	const FName RowNeither = SourcesRowOf(SourcesRunning(Neither, Burn));
	CataclysmTestWorld::RunClock(Player.World, 3.5f);

	AddInfo(FString::Printf(TEXT("CARRIED ROW BURN: tick %.4f with the row, %.4f with neither (x%.4f); rows %s and %s; "
								 "credited %.3f"),
							TickCarried, TickNeither, TickNeither > 0.0f ? TickCarried / TickNeither : 0.0f,
							*RowCarried.ToString(), *RowNeither.ToString(),
							SourcesCreditedTo(Carried, SourcesMoltenCleave)));
	TestTrue(TEXT("set-up: both burns have a tick"), TickCarried > 0.0f && TickNeither > 0.0f);
	TestEqual(TEXT("THE BURN WITH THE ROW CARRIES IT"), RowCarried, SourcesMoltenCleave);
	TestEqual(TEXT("AND IS SIZED AT THE SKILL'S LEVEL 3"), TickCarried / TickNeither,
			  static_cast<float>(Levels::DamageFactor(3)), 1.0e-4f);
	TestTrue(TEXT("CONTROL: a burn with neither carries no row"), RowNeither.IsNone());
	TestTrue(TEXT("AND THE CARRIED ROW'S TICKS CREDITED MOLTEN CLEAVE"),
			 SourcesCreditedTo(Carried, SourcesMoltenCleave) > 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesNoRowTest,
	"Cataclysm.SkillLevelSources.TheBasicAttacksBurnAndAnUnscaledCopyCarryNoRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The basic attack does not level (the owner's ruling QC): its burn carries no row and keeps its figure with a skill at
 * level 3. And a burn laid unscaled with no skill, the shape of a spread copy, carries no row and credits nothing.
 */
bool FCataclysmSkillLevelSourcesNoRowTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UCataclysmSkillTemplate* Basic = Player.IsUsable() ? SourcesBasicAttackOf(Player.Abilities) : nullptr;
	ACataclysmEnemyCharacter* BasicAtOne = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	ACataclysmEnemyCharacter* BasicAtThree = Player.World ? SourcesCreature(Player.World, 600.0f) : nullptr;
	ACataclysmEnemyCharacter* Copied = Player.World ? SourcesCreature(Player.World, 900.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player with its basic attack, and three creatures"),
				  Basic && BasicAtOne && BasicAtThree && Copied))
	{
		return false;
	}
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	Player.State->SetLevelAndExperience(4, 0);

	UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, BasicAtOne, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Basic);
	Player.State->SetSkillExperience(SourcesMoltenCleave, Levels::ExperienceToReach(3));
	UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, BasicAtThree, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Basic);
	UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Copied, 10.0f, 3.0f, Burn,
		/*bScalesWithInstigator=*/false);
	const float TickOne = SourcesPerTickOf(SourcesRunning(BasicAtOne, Burn));
	const float TickThree = SourcesPerTickOf(SourcesRunning(BasicAtThree, Burn));
	const FName BasicRow = SourcesRowOf(SourcesRunning(BasicAtOne, Burn));
	const FName CopiedRow = SourcesRowOf(SourcesRunning(Copied, Burn));
	CataclysmTestWorld::RunClock(Player.World, 3.5f);
	const int32 RowsCredited = BasicAtOne->GetHealthRemovedBySkill().Num() + BasicAtThree->GetHealthRemovedBySkill().Num()
		+ Copied->GetHealthRemovedBySkill().Num();

	AddInfo(FString::Printf(TEXT("NO ROW: the basic attack's burn ticks %.4f and %.4f with a skill at level 1 and 3, row "
								 "%s; an unscaled copy's row %s; rows credited %d"),
							TickOne, TickThree, *BasicRow.ToString(), *CopiedRow.ToString(), RowsCredited));
	TestTrue(TEXT("set-up: the basic attack's burns have a tick"), TickOne > 0.0f && TickThree > 0.0f);
	TestTrue(TEXT("THE BASIC ATTACK'S BURN CARRIES NO ROW"), BasicRow.IsNone());
	TestEqual(TEXT("AND KEEPS ITS FIGURE"), TickThree, TickOne, 1.0e-4f);
	TestTrue(TEXT("AN UNSCALED BURN WITH NO SKILL CARRIES NO ROW"), CopiedRow.IsNone());
	TestEqual(TEXT("AND NONE OF THEM CREDITS A SKILL"), RowsCredited, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesVoidSplinterTest,
	"Cataclysm.SkillLevelSources.AVoidSplinterFromASkillIsCreditedAndNotSized",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Void Splinter a skill lays carries the skill's row and credits it (F4: until slice 2a its skill was dropped), and it
 * is not sized by the level: it is a share of the creature's current health, which sizes itself. Two creatures at the
 * same health lose the same to it with the skill at level 1 and at level 3.
 */
bool FCataclysmSkillLevelSourcesVoidSplinterTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesMoltenCleave) : nullptr;
	ACataclysmEnemyCharacter* AtOne = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	ACataclysmEnemyCharacter* AtThree = Player.World ? SourcesCreature(Player.World, 600.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Molten Cleave, and two creatures"), Heavy && AtOne && AtThree))
	{
		return false;
	}
	const FGameplayTag Splinter = UGameplayTagsManager::Get().RequestGameplayTag(
		FName(TEXT("Keyword.DoT.VoidSplinter")), /*ErrorIfNotFound=*/false);
	Player.State->SetLevelAndExperience(4, 0);
	const auto HealthOf = [](ACataclysmEnemyCharacter* Creature)
	{
		return Creature->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	};
	const float StartOne = HealthOf(AtOne);
	const float StartThree = HealthOf(AtThree);

	const bool bLaidAtOne = UCataclysmSkillEffects::ApplyShareOfHealthOverTime(Player.Character, AtOne, 0.01f, 3.0f,
		Splinter, /*bScalesWithInstigator=*/true, Heavy);
	Player.State->SetSkillExperience(SourcesMoltenCleave, Levels::ExperienceToReach(3));
	const bool bLaidAtThree = UCataclysmSkillEffects::ApplyShareOfHealthOverTime(Player.Character, AtThree, 0.01f, 3.0f,
		Splinter, /*bScalesWithInstigator=*/true, Heavy);
	const FName Row = SourcesRowOf(SourcesRunning(AtOne, Splinter));
	CataclysmTestWorld::RunClock(Player.World, 3.5f);
	const float LostOne = StartOne - HealthOf(AtOne);
	const float LostThree = StartThree - HealthOf(AtThree);

	AddInfo(FString::Printf(TEXT("SKILL SPLINTER: row %s; lost %.4f at level 1 and %.4f at level 3; credited %.4f"),
							*Row.ToString(), LostOne, LostThree, SourcesCreditedTo(AtOne, SourcesMoltenCleave)));
	TestTrue(TEXT("set-up: the tag is known and both were laid"), Splinter.IsValid() && bLaidAtOne && bLaidAtThree);
	TestTrue(TEXT("set-up: the creatures started at the same health and lost some"),
			 FMath::IsNearlyEqual(StartOne, StartThree) && LostOne > 0.0f);
	TestEqual(TEXT("VOID SPLINTER FROM A SKILL CARRIES ITS ROW"), Row, SourcesMoltenCleave);
	TestTrue(TEXT("AND CREDITS IT"), SourcesCreditedTo(AtOne, SourcesMoltenCleave) > 0.0f);
	TestEqual(TEXT("AND IS NOT SIZED BY THE LEVEL"), LostThree, LostOne, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesLateBlowTest,
	"Cataclysm.SkillLevelSources.ABlowWhoseSkillHasGoneIsSizedAndCreditedByItsRow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A blow that names no skill object and carries Molten Cleave's row -- a gadget's or a trap's late shot, a buried axe's
 * leap (F3) -- is priced at the skill's level, as the design document's row "What a level does" says of anything priced
 * from the skill's percentage, and credits the skill. Level 3's blow sends 1.0567 squared times level 1's.
 */
bool FCataclysmSkillLevelSourcesLateBlowTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	ACataclysmEnemyCharacter* AtOne = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	ACataclysmEnemyCharacter* AtThree = Player.World ? SourcesCreature(Player.World, 600.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player and two creatures"), Player.IsUsable() && AtOne && AtThree))
	{
		return false;
	}
	Player.State->SetLevelAndExperience(4, 0);
	const auto StrikeWithTheRow = [&Player](ACataclysmEnemyCharacter* Target, FCataclysmDamageResult& Out)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.SkillRowWithNoSkill = SourcesMoltenCleave;
		Delivery.bCannotCriticallyStrike = true;
		return UCataclysmSkillEffects::ApplyHit(Player.Character, Target, 100.0f, FGameplayTagContainer(), Delivery, &Out);
	};

	FCataclysmDamageResult First;
	const float SentAtOne = StrikeWithTheRow(AtOne, First);
	Player.State->SetSkillExperience(SourcesMoltenCleave, Levels::ExperienceToReach(3));
	FCataclysmDamageResult Second;
	const float SentAtThree = StrikeWithTheRow(AtThree, Second);

	AddInfo(FString::Printf(TEXT("LATE BLOW: sent %.3f at level 1 and %.3f at level 3 (x%.4f); credited %.3f of %.3f"),
							SentAtOne, SentAtThree, SentAtOne > 0.0f ? SentAtThree / SentAtOne : 0.0f,
							SourcesCreditedTo(AtOne, SourcesMoltenCleave), First.DealtToHealth));
	TestTrue(TEXT("set-up: the blow landed and took health"), SentAtOne > 0.0f && First.DealtToHealth > 0.0f);
	TestEqual(TEXT("A BLOW CARRYING ONLY THE ROW IS SIZED AT THE SKILL'S LEVEL"), SentAtThree / SentAtOne,
			  static_cast<float>(Levels::DamageFactor(3)), 1.0e-4f);
	TestEqual(TEXT("AND CREDITS THE SKILL WITH WHAT IT TOOK"), SourcesCreditedTo(AtOne, SourcesMoltenCleave),
			  First.DealtToHealth, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesCastByTest,
	"Cataclysm.SkillLevelSources.ABlowCastInThePlayersNameIsCredited",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A skill's blow cast in the player's name by something else -- `CastBy` set, as a gadget's or a minion's copy carries
 * it -- is credited to the skill. Until slice 2a a blow with `CastBy` set credited nothing (F1); the design document's
 * earning row shares a kill among the skills that hurt it, and this is that skill's damage.
 */
bool FCataclysmSkillLevelSourcesCastByTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesMoltenCleave) : nullptr;
	ACataclysmEnemyCharacter* Struck = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	AActor* CastFrom = Player.World ? Player.World->SpawnActor<AActor>(FVector(0.0f, 200.0f, 0.0f), FRotator::ZeroRotator)
									: nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Molten Cleave, a creature and an actor to cast from"),
				  Heavy && Struck && CastFrom))
	{
		return false;
	}
	FCataclysmHitDelivery Delivery;
	Delivery.Skill = Heavy;
	Delivery.CastBy = CastFrom;
	Delivery.bCannotCriticallyStrike = true;
	FCataclysmDamageResult Result;
	const float Sent = UCataclysmSkillEffects::ApplyHit(Player.Character, Struck, 100.0f, FGameplayTagContainer(), Delivery,
														&Result);

	AddInfo(FString::Printf(TEXT("CAST BY: sent %.3f, took %.3f, credited %.3f"), Sent, Result.DealtToHealth,
							SourcesCreditedTo(Struck, SourcesMoltenCleave)));
	TestTrue(TEXT("set-up: the blow landed and took health"), Sent > 0.0f && Result.DealtToHealth > 0.0f);
	TestEqual(TEXT("A BLOW CAST IN THE PLAYER'S NAME CREDITS ITS SKILL"), SourcesCreditedTo(Struck, SourcesMoltenCleave),
			  Result.DealtToHealth, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesBurnKillTest,
	"Cataclysm.SkillLevelSources.AKillByASkillsBurnPaysTheSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A creature a skill's burn kills pays that skill its whole worth: every tick is credited before a death is handled
 * (slice 1b's place), and the killing tick with it. A Boss, so it is worth something here, at 5 health, which the
 * burn's first tick takes.
 */
bool FCataclysmSkillLevelSourcesBurnKillTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesMoltenCleave) : nullptr;
	ACataclysmEnemyCharacter* Burnt = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	UAbilitySystemComponent* BurntsSystem = Burnt ? Burnt->GetAbilitySystemComponent() : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Molten Cleave, and a creature"), Heavy && BurntsSystem))
	{
		return false;
	}
	// A BOSS, as the skill level death tests make one. The rarity first, then the health, because the rarity sets the
	// creature's starting figures again.
	constexpr int32 BossStep = 4;
	const int32 Worth = UCataclysmEnemyScore::ExperienceForAKill(UCataclysmEnemyScore::FloorIn(Player.World), BossStep);
	Burnt->SetRarityStep(BossStep);
	BurntsSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 5.0f);
	BurntsSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 5.0f);

	const bool bLaid = UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Burnt, 10.0f, 3.0f,
		UCataclysmSkillEffects::BurnTag(), /*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Heavy);
	CataclysmTestWorld::RunClock(Player.World, 3.5f);
	const bool bKilled = UCataclysmSkillEffects::IsDead(Burnt);
	const double Paid = Player.State->GetSkillExperience(SourcesMoltenCleave);

	AddInfo(FString::Printf(TEXT("BURN KILL: worth %d; killed %s; paid %.3f"), Worth, bKilled ? TEXT("yes") : TEXT("NO"),
							Paid));
	TestTrue(TEXT("set-up: a Boss is worth something here, and the burn was laid"), Worth > 0 && bLaid);
	TestTrue(TEXT("set-up: the burn killed it"), bKilled);
	TestEqual(TEXT("A KILL BY A SKILL'S BURN PAYS THE SKILL THE CREATURE'S WHOLE WORTH"), Paid,
			  static_cast<double>(Worth), 1.0e-3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesBurstTest,
	"Cataclysm.SkillLevelSources.ABurstOfAnAilmentsRemainingDamageIsCreditedToItsSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An ailment's remaining damage paid at once credits the skill that laid it, as its ticks would have (the coordinating
 * session's judgement 2). The burn is laid as `ASkillsBurnIsCreditedToItAndSizedByItsLevel` lays it; the burst is
 * dealt as `Cataclysm.RemainingDamage.AfterRealTicksTheBurstDealsWhatIsLeftAndEndsTheEffect` deals it
 * (`CataclysmRemainingDamageTests.cpp`), with the owner the effect's instigator, the player character.
 */
bool FCataclysmSkillLevelSourcesBurstTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesMoltenCleave) : nullptr;
	ACataclysmEnemyCharacter* Burnt = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Molten Cleave, and a creature"), Heavy && Burnt))
	{
		return false;
	}
	const FGameplayTag Burn = UCataclysmSkillEffects::BurnTag();
	Player.State->SetLevelAndExperience(4, 0);
	const auto HealthOf = [](ACataclysmEnemyCharacter* Creature)
	{
		return Creature->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	};

	const bool bLaid = UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Burnt, 10.0f, 5.0f, Burn,
		/*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Heavy);
	CataclysmTestWorld::RunClock(Player.World, 1.5f);
	const float CreditedBefore = SourcesCreditedTo(Burnt, SourcesMoltenCleave);
	const float HealthBefore = HealthOf(Burnt);
	const int32 Burst = UCataclysmSkillEffects::DealRemainingDamageOverTime(Player.Character, Burnt, 100.0f, Burn,
		/*bEndEach=*/true);
	const float TookByTheBurst = HealthBefore - HealthOf(Burnt);
	const float CreditedByTheBurst = SourcesCreditedTo(Burnt, SourcesMoltenCleave) - CreditedBefore;

	AddInfo(FString::Printf(TEXT("SKILL BURST: %d burst; credited %.3f by the ticks before, then %.3f by the burst, which "
								 "took %.3f"),
							Burst, CreditedBefore, CreditedByTheBurst, TookByTheBurst));
	TestTrue(TEXT("set-up: the burn was laid, ticked, and one effect burst"), bLaid && CreditedBefore > 0.0f && Burst == 1);
	TestTrue(TEXT("set-up: the burst took health"), TookByTheBurst > 0.0f);
	TestEqual(TEXT("THE BURST CREDITS THE BURN'S SKILL WITH WHAT IT TOOK"), CreditedByTheBurst, TookByTheBurst, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesHitAndBurnTest,
	"Cataclysm.SkillLevelSources.AKillIsSplitBetweenOneSkillsHitAndAnothersBurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A creature hurt by one skill's hit and killed by another's burn pays each skill its share of the creature's health,
 * end to end through `ACataclysmEnemyCharacter::HandleDeath`: the shape of the fault slice 1b fixed, with a tick as the
 * killing blow. The hit is struck as `Cataclysm.SkillLevels.ASkillsKillingBlowIsCountedInTheDeathsSplit` strikes it (no
 * critical); the burn kills as `AKillByASkillsBurnPaysTheSkill` kills. A first creature measures the hit's figure, W; the
 * second, a Boss so it is worth something, is given W + 15 health, so Molten Cleave's hit leaves it 15 and Emberhurl's
 * burn takes the rest. Molten Cleave's share is W / (W + 15) of the worth and Emberhurl's 15 / (W + 15).
 */
bool FCataclysmSkillLevelSourcesHitAndBurnTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	FSourcesPlayer Player = MakeSourcesPlayer();
	ON_SCOPE_EXIT
	{
		if (Player.World)
		{
			Player.World->DestroyWorld(/*bInformEngineOfWorld=*/false);
		}
	};
	const FName EmberhurlRow(TEXT("Demonic_Greataxe_Special"));
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesMoltenCleave) : nullptr;
	const UCataclysmSkillTemplate* Special = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, EmberhurlRow) : nullptr;
	ACataclysmEnemyCharacter* Measure = Player.World ? SourcesCreature(Player.World, 300.0f) : nullptr;
	ACataclysmEnemyCharacter* Split = Player.World ? SourcesCreature(Player.World, 600.0f) : nullptr;
	UAbilitySystemComponent* SplitsSystem = Split ? Split->GetAbilitySystemComponent() : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding Molten Cleave and Emberhurl, and two creatures"),
				  Heavy && Special && Measure && SplitsSystem))
	{
		return false;
	}
	const auto StrikeOnce = [&Player, Heavy](ACataclysmEnemyCharacter* Target, FCataclysmDamageResult& Out)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.Skill = Heavy;
		Delivery.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyHit(Player.Character, Target, 100.0f, FGameplayTagContainer(), Delivery, &Out);
	};

	// A BOSS, as the death tests make one. The rarity first, then the health, because the rarity sets the creature's
	// starting figures again; and both creatures are Bosses, so the hit's figure on one is its figure on the other.
	constexpr int32 BossStep = 4;
	const int32 Worth = UCataclysmEnemyScore::ExperienceForAKill(UCataclysmEnemyScore::FloorIn(Player.World), BossStep);
	Measure->SetRarityStep(BossStep);
	Split->SetRarityStep(BossStep);
	FCataclysmDamageResult Measured;
	StrikeOnce(Measure, Measured);
	const float Hit = Measured.DealtToHealth;
	constexpr float Left = 15.0f;
	SplitsSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Hit + Left);
	SplitsSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Hit + Left);

	FCataclysmDamageResult Struck;
	StrikeOnce(Split, Struck);
	const bool bAliveAfterTheHit = !UCataclysmSkillEffects::IsDead(Split);
	const bool bLaid = UCataclysmSkillEffects::ApplyDamageOverTime(Player.Character, Split, 10.0f, 5.0f,
		UCataclysmSkillEffects::BurnTag(), /*bScalesWithInstigator=*/true, /*DealtBy=*/nullptr, Special);
	CataclysmTestWorld::RunClock(Player.World, 5.5f);
	const bool bKilled = UCataclysmSkillEffects::IsDead(Split);
	const double PaidHeavy = Player.State->GetSkillExperience(SourcesMoltenCleave);
	const double PaidSpecial = Player.State->GetSkillExperience(EmberhurlRow);
	// THE EXPECTED SPLIT FROM WHAT EACH SKILL WAS CREDITED, as `ACataclysmPlayerState::GrantSkillExperience` splits it:
	// each credit over the larger of the maximum health and all that was credited. So health regained during the burn,
	// which its ticks then took again, moves the expected figures with the paid ones.
	const double CreditedHeavy = SourcesCreditedTo(Split, SourcesMoltenCleave);
	const double CreditedSpecial = SourcesCreditedTo(Split, EmberhurlRow);
	const double Over = FMath::Max(static_cast<double>(Hit + Left), CreditedHeavy + CreditedSpecial);

	AddInfo(FString::Printf(TEXT("HIT AND BURN: worth %d; the hit took %.3f of %.3f; credited %.3f to Molten Cleave and "
								 "%.3f to Emberhurl; killed %s; Molten Cleave paid %.3f, Emberhurl %.3f, together %.3f"),
							Worth, Struck.DealtToHealth, Hit + Left, CreditedHeavy, CreditedSpecial,
							bKilled ? TEXT("yes") : TEXT("NO"), PaidHeavy, PaidSpecial, PaidHeavy + PaidSpecial));
	TestTrue(TEXT("set-up: a Boss is worth something here, and the hit has a figure"), Worth > 0 && Hit > 0.0f);
	TestEqual(TEXT("set-up: the hit took the same on the second Boss"), Struck.DealtToHealth, Hit, 1.0e-3f);
	TestTrue(TEXT("set-up: the hit left it alive, and the burn was laid and killed it"), bAliveAfterTheHit && bLaid && bKilled);
	TestEqual(TEXT("MOLTEN CLEAVE WAS CREDITED ITS HIT"), CreditedHeavy, static_cast<double>(Hit), 1.0e-3);
	TestTrue(TEXT("EMBERHURL WAS CREDITED ALL ITS TICKS TOOK, THE KILLING TICK INCLUDED"),
			 CreditedSpecial >= static_cast<double>(Left) - 1.0e-3);
	TestEqual(TEXT("MOLTEN CLEAVE IS PAID ITS SHARE OF THE WORTH"), PaidHeavy,
			  static_cast<double>(Worth) * CreditedHeavy / Over, 1.0e-2);
	TestEqual(TEXT("EMBERHURL IS PAID ITS SHARE"), PaidSpecial, static_cast<double>(Worth) * CreditedSpecial / Over, 1.0e-2);
	TestEqual(TEXT("AND THE TWO ADD UP TO THE WHOLE WORTH"), PaidHeavy + PaidSpecial, static_cast<double>(Worth), 1.0e-2);
	return true;
}

// ==========================================================================
// Slice 2b: the minions a skill summons and the thralls it takes. Issue #2764.
// ==========================================================================

namespace CataclysmSkillLevelSourcesTest
{
	const FName SourcesSummonImp(TEXT("Demonic_Staff_Special")); // the Staff's Special
	const FName SourcesSubjugate(TEXT("Demonic_Staff_Ultimate")); // the Staff's Ultimate
	const FName SourcesCompel(TEXT("Demonic_Staff_Heavy")); // the Staff's Heavy
	constexpr float SourcesM = 100.0f;

	/**
	 * A possessed player at `Where` in `World` holding a Demonic Staff and the skills it grants, each with its row, as
	 * `Cataclysm.BasicReach`'s `FReachRig` equips a weapon (`CataclysmBasicReachTests.cpp`), with that rig's figures; at
	 * character level 4, so a skill can reach level 3; and a pool of 150 Fervour, a Ritualist's, for what Summon Imp and
	 * Subjugate reserve.
	 *
	 * `SourcesPlayerIn` is the same player holding another weapon of another damage type: a War Crossbow or a War Spear
	 * for the machines and the trap skill (the Saboteur rework's slice (a), 2026-12-02).
	 */
	FSourcesPlayer SourcesPlayerIn(UWorld* World, const FVector& Where, const TCHAR* DamageType, const TCHAR* Weapon)
	{
		FSourcesPlayer Out;
		Out.World = World;
		Out.State = World->SpawnActor<ACataclysmPlayerState>();
		APlayerController* Controller = World->SpawnActor<APlayerController>();
		ACataclysmPlayerCharacter* Character = World->SpawnActor<ACataclysmPlayerCharacter>(Where, FRotator::ZeroRotator);
		if (!Out.State || !Controller || !Character)
		{
			return Out;
		}
		Controller->SetPlayerState(Out.State);
		Controller->Possess(Character);
		UCataclysmAbilitySystemComponent* System = Out.State->GetCataclysmAbilitySystemComponent();
		UCataclysmWeaponSlotsComponent* Slots = Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
		if (!System || !Slots)
		{
			return Out;
		}
		Slots->SetDamageType(DamageType);
		Slots->EquipWeaponType(Weapon);
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), 10000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), 10000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetManaAttribute(), 1000.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetMaxClassResourceAttribute(), 150.0f);
		System->SetNumericAttributeBase(UCataclysmClassResourceAttributeSet::GetClassResourceAttribute(), 150.0f);
		Out.State->SetLevelAndExperience(4, 0);
		Out.Character = Character;
		Out.Abilities = System;
		return Out;
	}

	FSourcesPlayer SourcesStaffPlayerIn(UWorld* World, const FVector& Where)
	{
		return SourcesPlayerIn(World, Where, TEXT("Demonic"), TEXT("Staff"));
	}

	/** The player's summon skill whose row is `Row`, or null: Summon Imp or Subjugate. */
	UCataclysmSummonSkill* SourcesSummonSkillOfRow(UAbilitySystemComponent* Abilities, FName Row)
	{
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			UCataclysmSummonSkill* Skill = Cast<UCataclysmSummonSkill>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/**
	 * A creature to be struck, with nothing between a blow and its health but the blow's own resolution: no evasion and
	 * no block, as `Cataclysm.CombatEvents.AMinionsBlowPutsTheMinionInCombatAndNotItsSummoner` sets its creature, and no
	 * armour, so two blows' figures compare as they were dealt. 2,000 health unless a test says otherwise.
	 *
	 * 2,000 AND NOT MORE, BECAUSE A BLOW IS READ AS THE DIFFERENCE OF TWO HEALTH READINGS. A float near 2,000 moves
	 * in steps of 1/8192, about 0.00012, eight times inside the 0.001 the comparisons allow. This was 50,000 until
	 * window skills-2b-w1 (2026-11-20), where a float moves in steps of 1/256, about 0.0039, and a level 3 imp's swing
	 * read 58.621094 against the 58.622284 credited for it; a thrall's read 111.660156 against 111.661491. The most
	 * any test here dealt to one such creature was 648, two of the summon cap's explosions, until issue #2787's
	 * branch B removed the cap; that test now explodes one imp beside each of its creatures, so each stays alive.
	 */
	ACataclysmEnemyCharacter* SourcesStruckCreature(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetHealth(2'000.0f);
			Made->SetArmour(0.0f);
			UAbilitySystemComponent* System = Made->GetAbilitySystemComponent();
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
		}
		return Made;
	}

	/** A creature's health now. */
	float SourcesHealthOf(const ACataclysmEnemyCharacter* Creature)
	{
		return Creature->GetAbilitySystemComponent()->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute());
	}

	/** What one swing of `Imp` took from `Creature`, as the combat event test above deals it (`AttackTarget`). */
	float SourcesSwingOf(ACataclysmMinion* Imp, ACataclysmEnemyCharacter* Creature)
	{
		const float Before = SourcesHealthOf(Creature);
		Imp->AttackTarget(Creature);
		return Before - SourcesHealthOf(Creature);
	}

	/** What one blow by `Striker` at 100% of its own damage took from `Creature`, as the thrall gear test's `BlowFrom`. */
	float SourcesBlowFrom(AActor* Striker, ACataclysmEnemyCharacter* Creature)
	{
		const float Before = SourcesHealthOf(Creature);
		UCataclysmSkillEffects::ApplyHit(Striker, Creature, 100.0f);
		return Before - SourcesHealthOf(Creature);
	}

	/**
	 * A creature at Common with the thrall gear test's figures (`Cataclysm.MinionGear.
	 * AThrallHitsHarderForItsCommandersIncreasedMinionDamage`): 1,000 health and 100 attack damage; then hurt to 520, as
	 * `Cataclysm.Command.SubjugateTakesAnEnemyTheBlowLeftBelowHalfHealth` hurts its creature, so Subjugate's own blow
	 * carries it under half.
	 */
	ACataclysmEnemyCharacter* SourcesCreatureToTake(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Made)
		{
			Made->SetHealth(1'000.0f);
			Made->SetAttackDamage(100.0f);
			Made->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(),
																	  520.0f);
		}
		return Made;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesImpBlowTest,
	"Cataclysm.SkillLevelSources.ASummonedImpsBlowCreditsSummonImpAndIsScaledByItsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An imp Summon Imp summons credits the skill with what its swing takes, and its swing grows with the skill's level,
 * READ ONCE WHEN IT WAS SUMMONED: the owner's ruling of 2026-11-19, "Yes, they scale too", and judgement 4. Issue
 * #2764, slice 2b. The imps are summoned on the real character as
 * `Cataclysm.Passives.RekindledKeepsARealRitualistsImpWhoseTimeRunsOut` summons one (`SummonOne`), from the
 * Staff's own granted Summon Imp with its row; each swing is dealt as
 * `Cataclysm.CombatEvents.AMinionsBlowPutsTheMinionInCombatAndNotItsSummoner` deals it. The first imp is summoned at
 * level 1, the skill raised to level 3, and a second summoned: the second's swing takes 1.0567 squared times the
 * first's, and the first's next swing, after the level, takes what its first did.
 */
bool FCataclysmSkillLevelSourcesImpBlowTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Summon = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSummonImp) : nullptr;
	ACataclysmEnemyCharacter* AtOne = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtThree = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Later = SourcesStruckCreature(World, FVector(9.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Summon Imp, and three creatures. If the skill is "
					   "missing, DT_WeaponSkills may be older than game/Data/WeaponSkills.csv"),
				  Summon && AtOne && AtThree && Later))
	{
		return false;
	}

	ACataclysmMinion* First = Summon->SummonOne();
	Player.State->SetSkillExperience(SourcesSummonImp, Levels::ExperienceToReach(3));
	ACataclysmMinion* Second = Summon->SummonOne();
	if (!TestTrue(TEXT("set-up: two imps summoned"), First && Second))
	{
		return false;
	}
	const float TookAtOne = SourcesSwingOf(First, AtOne);
	const float TookAtThree = SourcesSwingOf(Second, AtThree);
	const float TookLater = SourcesSwingOf(First, Later);

	AddInfo(FString::Printf(TEXT("IMP BLOW: rows %s and %s; factors %.4f and %.4f; a swing took %.3f at level 1 and %.3f at "
								 "level 3 (x%.4f); the first imp's after the level %.3f; credited %.3f and %.3f"),
							*First->SummoningSkillRow.ToString(), *Second->SummoningSkillRow.ToString(),
							First->LevelFactorOnCreatures, Second->LevelFactorOnCreatures, TookAtOne, TookAtThree,
							TookAtOne > 0.0f ? TookAtThree / TookAtOne : 0.0f, TookLater,
							SourcesCreditedTo(AtOne, SourcesSummonImp), SourcesCreditedTo(AtThree, SourcesSummonImp)));
	TestTrue(TEXT("set-up: each swing took health"), TookAtOne > 0.0f && TookAtThree > 0.0f && TookLater > 0.0f);
	TestEqual(TEXT("AN IMP SUMMON IMP SUMMONED CARRIES ITS ROW"), First->SummoningSkillRow, SourcesSummonImp);
	TestEqual(TEXT("THE LEVEL 3 IMP'S SWING IS 1.0567 SQUARED TIMES THE LEVEL 1 IMP'S"), TookAtThree / TookAtOne,
			  static_cast<float>(Levels::DamageFactor(3)), 1.0e-3f);
	TestEqual(TEXT("AN IMP SUMMONED BEFORE THE LEVEL KEEPS THE FACTOR IT WAS SUMMONED WITH"), TookLater, TookAtOne, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 1 IMP'S SWING IS CREDITED TO SUMMON IMP"), SourcesCreditedTo(AtOne, SourcesSummonImp),
			  TookAtOne, 1.0e-3f);
	TestEqual(TEXT("AND THE LEVEL 3 IMP'S"), SourcesCreditedTo(AtThree, SourcesSummonImp), TookAtThree, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesUnmadeMinionTest,
	"Cataclysm.SkillLevelSources.AMinionNoSkillMadeCreditsNothing",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A minion no skill made credits nothing and keeps factor 1, though its summoner holds Summon Imp at level 3: the
 * coordinating session's judgement 3 (accepted 2026-11-19), "minions no skill made credit nothing". Issue #2764, slice
 * 2b. The imp is spawned directly, as `Cataclysm.CombatEvents.AMinionsBlowPutsTheMinionInCombatAndNotItsSummoner`
 * spawns its imp: the way a risen imp, a Warhound or Tyrant's Minion is made, with no summon skill behind it.
 */
bool FCataclysmSkillLevelSourcesUnmadeMinionTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	ACataclysmEnemyCharacter* Struck = SourcesStruckCreature(World, FVector(4.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding a Staff, and a creature"),
				  Player.IsUsable() && SourcesSummonSkillOfRow(Player.Abilities, SourcesSummonImp) && Struck))
	{
		return false;
	}
	Player.State->SetSkillExperience(SourcesSummonImp, Levels::ExperienceToReach(3));
	ACataclysmMinion* Imp = ACataclysmMinion::Spawn(Player.Character, FVector(3.0f * SourcesM, 0.0f, 0.0f),
													/*Lifetime=*/20.0f, /*bBurns=*/false, /*TypeName=*/TEXT("Imp"));
	if (!TestNotNull(TEXT("set-up: an imp spawned with no skill"), Imp))
	{
		return false;
	}
	const float Took = SourcesSwingOf(Imp, Struck);

	AddInfo(FString::Printf(TEXT("UNMADE MINION: row %s, factor %.4f; its swing took %.3f; rows credited %d"),
							*Imp->SummoningSkillRow.ToString(), Imp->LevelFactorOnCreatures, Took,
							Struck->GetHealthRemovedBySkill().Num()));
	TestTrue(TEXT("set-up: its swing took health"), Took > 0.0f);
	TestTrue(TEXT("A MINION NO SKILL MADE CARRIES NO ROW"), Imp->SummoningSkillRow.IsNone());
	TestEqual(TEXT("AND NO LEVEL FACTOR"), Imp->LevelFactorOnCreatures, 1.0f);
	TestEqual(TEXT("AND ITS SWING CREDITS NO SKILL"), Struck->GetHealthRemovedBySkill().Num(), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesThrallTest,
	"Cataclysm.SkillLevelSources.AThrallsBlowCreditsSubjugateAndIsScaledByItsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A thrall Subjugate took credits the skill with what its blows take from a creature, and its blows grow with the
 * skill's level, read once at the take: judgement 3, "Subjugate's thralls credit Subjugate", and the owner's ruling of
 * 2026-11-19. Issue #2764, slice 2b. Each creature is taken as
 * `Cataclysm.Command.SubjugateTakesAnEnemyTheBlowLeftBelowHalfHealth` takes its wounded one -- hurt to 520 of 1,000,
 * so the skill's own blow carries it under half -- by the Staff's own Subjugate with its row, calling `Possess` as the
 * skill's activation does; each thrall's blow is struck as
 * `Cataclysm.MinionGear.AThrallHitsHarderForItsCommandersIncreasedMinionDamage` strikes it, never a critical strike.
 * The first is taken at level 1, the skill raised to level 3, and a second taken; then each strikes a creature of its
 * own. The second's blow takes 1.0567 squared times the first's, the first keeping its level 1 factor after the level.
 */
bool FCataclysmSkillLevelSourcesThrallTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* TakenAtOne = SourcesCreatureToTake(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"),
				  Take && TakenAtOne))
	{
		return false;
	}
	if (!TestTrue(TEXT("set-up: Subjugate takes the first creature"), Take->Possess()))
	{
		return false;
	}
	Player.State->SetSkillExperience(SourcesSubjugate, Levels::ExperienceToReach(3));
	// THE SECOND CREATURE ONLY NOW, so the first take had one enemy within the skill's range to choose.
	ACataclysmEnemyCharacter* TakenAtThree = SourcesCreatureToTake(World, FVector(0.0f, 3.0f * SourcesM, 0.0f));
	if (!TestTrue(TEXT("set-up: Subjugate takes the second creature"), TakenAtThree && Take->Possess()))
	{
		return false;
	}
	// AND THE CREATURES THEY STRIKE, past the skill's 15 m, after both takes.
	ACataclysmEnemyCharacter* StruckByOne = SourcesStruckCreature(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByThree = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two creatures to strike"), StruckByOne && StruckByThree))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const float TookByOne = SourcesBlowFrom(TakenAtOne, StruckByOne);
	const float TookByThree = SourcesBlowFrom(TakenAtThree, StruckByThree);

	AddInfo(FString::Printf(TEXT("THRALL BLOW: rows %s and %s; factors %.4f and %.4f; a blow took %.3f at level 1 and %.3f "
								 "at level 3 (x%.4f); credited %.3f and %.3f"),
							*TakenAtOne->TakenBySkillRow.ToString(), *TakenAtThree->TakenBySkillRow.ToString(),
							TakenAtOne->TakenLevelFactorOnCreatures, TakenAtThree->TakenLevelFactorOnCreatures, TookByOne,
							TookByThree, TookByOne > 0.0f ? TookByThree / TookByOne : 0.0f,
							SourcesCreditedTo(StruckByOne, SourcesSubjugate),
							SourcesCreditedTo(StruckByThree, SourcesSubjugate)));
	TestTrue(TEXT("set-up: both are commanded by the player"),
			 UCataclysmCommand::CommanderOf(TakenAtOne) == Player.Character
				 && UCataclysmCommand::CommanderOf(TakenAtThree) == Player.Character);
	TestTrue(TEXT("set-up: each blow took health"), TookByOne > 0.0f && TookByThree > 0.0f);
	TestEqual(TEXT("A THRALL SUBJUGATE TOOK CARRIES ITS ROW"), TakenAtOne->TakenBySkillRow, SourcesSubjugate);
	TestEqual(TEXT("THE LEVEL 3 THRALL'S BLOW IS 1.0567 SQUARED TIMES THE LEVEL 1 THRALL'S"), TookByThree / TookByOne,
			  static_cast<float>(Levels::DamageFactor(3)), 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 1 THRALL'S BLOW IS CREDITED TO SUBJUGATE"), SourcesCreditedTo(StruckByOne, SourcesSubjugate),
			  TookByOne, 1.0e-3f);
	TestEqual(TEXT("AND THE LEVEL 3 THRALL'S"), SourcesCreditedTo(StruckByThree, SourcesSubjugate), TookByThree, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesHitAndImpTest,
	"Cataclysm.SkillLevelSources.AKillIsSplitBetweenAHitSkillAndAMinionSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A creature hurt by one skill's hit and killed by another skill's imp pays each skill its share of the creature's
 * health, end to end through `ACataclysmEnemyCharacter::HandleDeath`. Issue #2764, slice 2b. The shape of
 * `AKillIsSplitBetweenOneSkillsHitAndAnothersBurn` above, with the Staff's Compel striking as Molten Cleave strikes
 * there and Summon Imp's imp, summoned and swinging as `ASummonedImpsBlowCreditsSummonImpAndIsScaledByItsLevel` does,
 * in place of the burn. Both creatures are Bosses, so the kill is worth something; the second is given W + 15 health, W
 * being the hit's figure on the first, so Compel's hit leaves it 15 and the imp's swing takes the rest.
 */
bool FCataclysmSkillLevelSourcesHitAndImpTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	const UCataclysmSkillTemplate* Heavy = Player.IsUsable() ? SourcesSkillOfRow(Player.Abilities, SourcesCompel) : nullptr;
	UCataclysmSummonSkill* Summon = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSummonImp) : nullptr;
	ACataclysmEnemyCharacter* Measure = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Split = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmMinion* Imp = Summon ? Summon->SummonOne() : nullptr;
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Compel and Summon Imp, an imp, and two creatures"),
				  Heavy && Imp && Measure && Split))
	{
		return false;
	}
	const auto StrikeOnce = [&Player, Heavy](ACataclysmEnemyCharacter* Target, FCataclysmDamageResult& Out)
	{
		FCataclysmHitDelivery Delivery;
		Delivery.Skill = Heavy;
		Delivery.bCannotCriticallyStrike = true;
		UCataclysmSkillEffects::ApplyHit(Player.Character, Target, 100.0f, FGameplayTagContainer(), Delivery, &Out);
	};
	// BOSSES, as the death tests make them. The rarity first, because it sets the creature's starting figures again;
	// then no evasion, block or armour once more, and the health.
	constexpr int32 BossStep = 4;
	const int32 Worth = UCataclysmEnemyScore::ExperienceForAKill(UCataclysmEnemyScore::FloorIn(World), BossStep);
	for (ACataclysmEnemyCharacter* Boss : {Measure, Split})
	{
		Boss->SetRarityStep(BossStep);
		Boss->SetArmour(0.0f);
		UAbilitySystemComponent* System = Boss->GetAbilitySystemComponent();
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
		System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
	}
	FCataclysmDamageResult Measured;
	StrikeOnce(Measure, Measured);
	const float Hit = Measured.DealtToHealth;
	constexpr float Left = 15.0f;
	UAbilitySystemComponent* SplitsSystem = Split->GetAbilitySystemComponent();
	SplitsSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxHealthAttribute(), Hit + Left);
	SplitsSystem->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetHealthAttribute(), Hit + Left);

	FCataclysmDamageResult Struck;
	StrikeOnce(Split, Struck);
	const bool bAliveAfterTheHit = !UCataclysmSkillEffects::IsDead(Split);
	Imp->AttackTarget(Split);
	const bool bKilled = UCataclysmSkillEffects::IsDead(Split);
	const double PaidHeavy = Player.State->GetSkillExperience(SourcesCompel);
	const double PaidImp = Player.State->GetSkillExperience(SourcesSummonImp);
	// THE EXPECTED SPLIT FROM WHAT EACH SKILL WAS CREDITED, as `ACataclysmPlayerState::GrantSkillExperience` splits it.
	const double CreditedHeavy = SourcesCreditedTo(Split, SourcesCompel);
	const double CreditedImp = SourcesCreditedTo(Split, SourcesSummonImp);
	const double Over = FMath::Max(static_cast<double>(Hit + Left), CreditedHeavy + CreditedImp);

	AddInfo(FString::Printf(TEXT("HIT AND IMP: worth %d; the hit took %.3f of %.3f; credited %.3f to Compel and %.3f to "
								 "Summon Imp; killed %s; Compel paid %.3f, Summon Imp %.3f, together %.3f"),
							Worth, Struck.DealtToHealth, Hit + Left, CreditedHeavy, CreditedImp,
							bKilled ? TEXT("yes") : TEXT("NO"), PaidHeavy, PaidImp, PaidHeavy + PaidImp));
	TestTrue(TEXT("set-up: a Boss is worth something here, and the hit has a figure"), Worth > 0 && Hit > 0.0f);
	TestEqual(TEXT("set-up: the hit took the same on the second Boss"), Struck.DealtToHealth, Hit, 1.0e-3f);
	TestTrue(TEXT("set-up: the hit left it alive, and the imp's swing killed it"), bAliveAfterTheHit && bKilled);
	TestEqual(TEXT("COMPEL WAS CREDITED ITS HIT"), CreditedHeavy, static_cast<double>(Hit), 1.0e-3);
	TestTrue(TEXT("SUMMON IMP WAS CREDITED WHAT ITS IMP'S KILLING SWING TOOK"),
			 CreditedImp >= static_cast<double>(Left) - 1.0e-3);
	TestEqual(TEXT("COMPEL IS PAID ITS SHARE OF THE WORTH"), PaidHeavy, static_cast<double>(Worth) * CreditedHeavy / Over,
			  1.0e-2);
	TestEqual(TEXT("SUMMON IMP IS PAID ITS SHARE"), PaidImp, static_cast<double>(Worth) * CreditedImp / Over, 1.0e-2);
	TestEqual(TEXT("AND THE TWO ADD UP TO THE WHOLE WORTH"), PaidHeavy + PaidImp, static_cast<double>(Worth), 1.0e-2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesCapExplosionTest,
	"Cataclysm.SkillLevelSources.AMinionsExplosionCreditsNothingAndIsSizedByTheLevelItWasSummonedAt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * An imp's explosion, which a passive sets off (`minion_explodes_on_death`), credits nothing, and it is sized by the
 * level the imp was summoned at. Issue #2764, slice 2b, ruled 2026-11-20 (Q-B, option b): judgement 2 says damage a
 * passive adds credits nothing; "scaling follows the figure", a share of the imp's own blow. The explosion is dealt by
 * `Explode`, the call `HandleDeath` makes under `minion_explodes_on_death`. One imp is summoned at level 1 and, with the
 * skill raised to level 3, another at level 3; each is moved beside a creature of its own and explodes there.
 *
 * THIS TEST ALSO CHECKED THE SUMMON CAP'S EXPLOSION, CREDITED TO SUMMON IMP, until issue #2787's branch B: the owner's
 * ruling of 2026-11-20 dropped "Summoning a fourth destroys the oldest, which explodes for damage in a 3 meter radius"
 * with the cap ("Drop it with the cap"), so every minion explosion credits nothing now, and this keeps the passive's half.
 */
bool FCataclysmSkillLevelSourcesCapExplosionTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Summon = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSummonImp) : nullptr;
	// TWO CREATURES 30 M OUT, ONE ALONG X AND ONE ALONG Y, past the 3 m of an explosion at the player's feet, where the
	// summon makes each imp: it is not activated.
	ACataclysmEnemyCharacter* ByTheFirst = SourcesStruckCreature(World, FVector(30.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* ByTheSecond = SourcesStruckCreature(World, FVector(0.0f, 30.0f * SourcesM, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Summon Imp, and two creatures"),
				  Summon && ByTheFirst && ByTheSecond))
	{
		return false;
	}
	ACataclysmMinion* AtOne = Summon->SummonOne();
	Player.State->SetSkillExperience(SourcesSummonImp, Levels::ExperienceToReach(3));
	ACataclysmMinion* AtThree = Summon->SummonOne();
	if (!TestTrue(TEXT("set-up: an imp summoned at level 1, and one at level 3"), AtOne && AtThree))
	{
		return false;
	}
	const auto ExplodeBeside = [](ACataclysmMinion* Imp, ACataclysmEnemyCharacter* Creature, const FVector& At)
	{
		const float Before = SourcesHealthOf(Creature);
		Imp->SetActorLocation(At);
		Imp->Explode();
		return Before - SourcesHealthOf(Creature);
	};
	const float TookAtOne = ExplodeBeside(AtOne, ByTheFirst, FVector(29.0f * SourcesM, 0.0f, 0.0f));
	const float TookAtThree = ExplodeBeside(AtThree, ByTheSecond, FVector(0.0f, 29.0f * SourcesM, 0.0f));

	AddInfo(FString::Printf(TEXT("MINION EXPLOSION: a level 1 imp's took %.3f and a level 3 imp's %.3f (x%.4f); %d and %d "
								 "rows were credited"),
							TookAtOne, TookAtThree, TookAtOne > 0.0f ? TookAtThree / TookAtOne : 0.0f,
							ByTheFirst->GetHealthRemovedBySkill().Num(), ByTheSecond->GetHealthRemovedBySkill().Num()));
	TestTrue(TEXT("set-up: both explosions took health"), TookAtOne > 0.0f && TookAtThree > 0.0f);
	TestEqual(TEXT("THE LEVEL 1 IMP'S EXPLOSION CREDITS NOTHING"), ByTheFirst->GetHealthRemovedBySkill().Num(), 0);
	TestEqual(TEXT("AND NEITHER DOES THE LEVEL 3 IMP'S"), ByTheSecond->GetHealthRemovedBySkill().Num(), 0);
	TestEqual(TEXT("A LEVEL 3 IMP'S EXPLOSION IS 1.0567 SQUARED TIMES A LEVEL 1 IMP'S"), TookAtThree / TookAtOne,
			  static_cast<float>(Levels::DamageFactor(3)), 1.0e-3f);
	return true;
}

// ==========================================================================
// Issue #2784: a thrall sets alight what it strikes, and a minion's burn grows with its skill's level.
// ==========================================================================

namespace CataclysmThrallBurnTest
{
	using namespace CataclysmSkillLevelSourcesTest;

	/** The burn running on `Creature`: its figure a tick, -1 when there is none, and the row it credits. */
	struct FBurnOn
	{
		float PerTick = -1.0f;
		FName Row;
	};

	FBurnOn BurnOn(ACataclysmEnemyCharacter* Creature)
	{
		const FActiveGameplayEffect* Running = SourcesRunning(Creature, UCataclysmSkillEffects::BurnTag());
		FBurnOn Out;
		Out.PerTick = SourcesPerTickOf(Running);
		Out.Row = SourcesRowOf(Running);
		return Out;
	}

	/** A creature at `Where` that strikes as `SourcesCreatureToTake`'s does, with no chance of its own to burn. */
	ACataclysmEnemyCharacter* Striker(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Made = SourcesCreatureToTake(World, Where);
		if (Made)
		{
			Made->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBurnChanceAttribute(),
																	  0.0f);
		}
		return Made;
	}

	/** The burn's figure a tick at level 1: `DoT_Burn`'s flat 25 a second, at the one-second base tick. */
	constexpr float BurnAtLevelOne = 25.0f;
}

// --------------------------------------------------------------------------------------------------------------------
// TB1. A creature the player took sets alight what it strikes; the same creature not taken does not.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallBurnStrikeTest,
	"Cataclysm.ThrallBurn.ATakenCreatureSetsAlightWhatItStrikes",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Subjugate's row: "...fights for you until it dies, keeps its own abilities, and sets alight what it strikes." Issue
 * #2784, ruled 2026-11-22 (Q3). A creature taken by the Staff's own Subjugate at level 1, as
 * `Cataclysm.SkillLevelSources.AThrallsBlowCreditsSubjugateAndIsScaledByItsLevel` takes one, strikes a creature: it
 * burns, at 25 a tick. THE CONTROL: a creature of the same figures that nobody took strikes another, its blow dealt, and
 * nothing burns. Neither striker has a chance of its own to burn. Prints "THRALL BURN".
 */
bool FCataclysmThrallBurnStrikeTest::RunTest(const FString&)
{
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* Taken = Striker(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"), Take && Taken)
		|| !TestTrue(TEXT("set-up: Subjugate takes it"), Take->Possess()))
	{
		return false;
	}
	// THE OTHERS ONLY NOW, past the skill's 15 m, so the take had one enemy within range to choose.
	ACataclysmEnemyCharacter* Free = Striker(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByTaken = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByFree = SourcesStruckCreature(World, FVector(80.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a creature nobody took, and two to strike"), Free && StruckByTaken && StruckByFree))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const float TookByTaken = SourcesBlowFrom(Taken, StruckByTaken);
	const float TookByFree = SourcesBlowFrom(Free, StruckByFree);
	const FBurnOn Burning = BurnOn(StruckByTaken);
	const FBurnOn NotBurning = BurnOn(StruckByFree);
	AddInfo(FString::Printf(TEXT("THRALL BURN: the taken creature's blow took %.3f and left a burn of %.3f a tick; the "
								 "free creature's took %.3f and left %.3f"),
							TookByTaken, Burning.PerTick, TookByFree, NotBurning.PerTick));

	TestTrue(TEXT("set-up: the taken creature is commanded by the player"),
			 UCataclysmCommand::CommanderOf(Taken) == Player.Character);
	TestTrue(TEXT("set-up: both blows were dealt"), TookByTaken > 0.0f && TookByFree > 0.0f);
	TestEqual(TEXT("THE TAKEN CREATURE'S BLOW SETS ITS TARGET ALIGHT, AT 25 A TICK"), Burning.PerTick, BurnAtLevelOne,
			  1.0e-3f);
	TestEqual(TEXT("CONTROL: THE FREE CREATURE'S BLOW SETS NOTHING ALIGHT"), NotBurning.PerTick, -1.0f);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// TB2. A thrall's burn credits Subjugate and grows with the level it was taken at.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallBurnLevelTest,
	"Cataclysm.ThrallBurn.TheThrallsBurnCreditsSubjugateAndGrowsWithItsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #2784, ruled 2026-11-22 (Q4) from the owner's answer of 2026-11-19, "Yes, they scale too": the burn a thrall
 * lays credits the skill that took it and is multiplied by the factor its blow takes, read at the take. One creature is
 * taken at level 1 and, with Subjugate raised to level 3, another; each strikes a creature of its own. The level 1
 * thrall's burn ticks 25 (THE CONTROL) and the level 3 thrall's 25 times 1.0567 squared; both credit Subjugate. Prints
 * "THRALL BURN LEVEL".
 */
bool FCataclysmThrallBurnLevelTest::RunTest(const FString&)
{
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* TakenAtOne = Striker(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"),
				  Take && TakenAtOne)
		|| !TestTrue(TEXT("set-up: Subjugate takes the first creature at level 1"), Take->Possess()))
	{
		return false;
	}
	Player.State->SetSkillExperience(SourcesSubjugate, Levels::ExperienceToReach(3));
	ACataclysmEnemyCharacter* TakenAtThree = Striker(World, FVector(0.0f, 3.0f * SourcesM, 0.0f));
	if (!TestTrue(TEXT("set-up: Subjugate takes the second creature at level 3"), TakenAtThree && Take->Possess()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* StruckByOne = SourcesStruckCreature(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByThree = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two creatures to strike"), StruckByOne && StruckByThree))
	{
		return false;
	}
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	SourcesBlowFrom(TakenAtOne, StruckByOne);
	SourcesBlowFrom(TakenAtThree, StruckByThree);
	const FBurnOn AtOne = BurnOn(StruckByOne);
	const FBurnOn AtThree = BurnOn(StruckByThree);
	const float Factor = static_cast<float>(Levels::DamageFactor(3));
	AddInfo(FString::Printf(TEXT("THRALL BURN LEVEL: factors %.4f and %.4f; burns %.4f and %.4f a tick (x%.4f); rows %s "
								 "and %s"),
							TakenAtOne->TakenLevelFactorOnCreatures, TakenAtThree->TakenLevelFactorOnCreatures,
							AtOne.PerTick, AtThree.PerTick, AtOne.PerTick > 0.0f ? AtThree.PerTick / AtOne.PerTick : 0.0f,
							*AtOne.Row.ToString(), *AtThree.Row.ToString()));

	TestEqual(TEXT("CONTROL: THE LEVEL 1 THRALL'S BURN TICKS 25"), AtOne.PerTick, BurnAtLevelOne, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 3 THRALL'S TICKS 25 TIMES 1.0567 SQUARED"), AtThree.PerTick, BurnAtLevelOne * Factor, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 1 THRALL'S BURN CREDITS SUBJUGATE"), AtOne.Row, SourcesSubjugate);
	TestEqual(TEXT("AND THE LEVEL 3 THRALL'S"), AtThree.Row, SourcesSubjugate);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// TB3. An evaded blow sets nothing alight.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallBurnEvadedTest,
	"Cataclysm.ThrallBurn.AnEvadedBlowSetsNothingAlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #2784 (Q3), the imp's swing's rule (#1156): only a blow that was not evaded sets anything alight. A thrall
 * strikes a creature with 100 evasion, and the blow is evaded: nothing burns. THE CONTROL: the same thrall strikes a
 * creature with none, and it burns. Prints "EVADED".
 */
bool FCataclysmThrallBurnEvadedTest::RunTest(const FString&)
{
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* Taken = Striker(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"), Take && Taken)
		|| !TestTrue(TEXT("set-up: Subjugate takes it"), Take->Possess()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Evading = SourcesStruckCreature(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Plain = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: two creatures to strike"), Evading && Plain))
	{
		return false;
	}
	Evading->GetAbilitySystemComponent()->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(),
																 100.0f);
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	// EVASION IS CAPPED AT 60 SINCE 2026-12-16, so 100 evasion alone no longer makes the evade certain: the roll is pinned
	// at 0. The creature struck beside it holds none, so it is not evaded on that roll.
	const CataclysmTestWorld::FScopedEvasionRoll EvadesWhatItCan(0.0f);
	FCataclysmDamageResult Evaded;
	UCataclysmSkillEffects::ApplyHit(Taken, Evading, 100.0f, FGameplayTagContainer(), FCataclysmHitDelivery(), &Evaded);
	FCataclysmDamageResult Landed;
	UCataclysmSkillEffects::ApplyHit(Taken, Plain, 100.0f, FGameplayTagContainer(), FCataclysmHitDelivery(), &Landed);
	const FBurnOn OnEvading = BurnOn(Evading);
	const FBurnOn OnPlain = BurnOn(Plain);
	AddInfo(FString::Printf(TEXT("EVADED: evaded %d, burn %.3f; landed %d, burn %.3f"), Evaded.bEvaded ? 1 : 0,
							OnEvading.PerTick, Landed.bEvaded ? 0 : 1, OnPlain.PerTick));

	TestTrue(TEXT("set-up: the blow on the creature with 100 evasion was evaded"), Evaded.bEvaded);
	TestFalse(TEXT("set-up: the blow on the plain creature was not"), Landed.bEvaded);
	TestEqual(TEXT("AN EVADED BLOW SETS NOTHING ALIGHT"), OnEvading.PerTick, -1.0f);
	TestEqual(TEXT("CONTROL: THE SAME THRALL'S LANDED BLOW DOES"), OnPlain.PerTick, BurnAtLevelOne, 1.0e-3f);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// TB4. A creature a taken creature commands -- as a taken Gatekeeper's imp is -- sets nothing alight.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallBurnCommandedByAThrallTest,
	"Cataclysm.ThrallBurn.ACreatureATakenCreatureCommandsSetsNothingAlight",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #2784, ruled 2026-11-22 (Q2): the sentence's "it" is the creature taken, and a taken Gatekeeper's imps are its
 * ability's summons. The Gatekeeper gives each imp it makes while taken an owner, itself (`Imp->SetOwner(this)`, issue
 * #2791), so the imp's commander is the Gatekeeper and not the player. This gives a creature the same owner, a taken
 * creature, and has it strike: nothing burns. THE CONTROL: the taken creature's own blow sets its target alight.
 * Prints "COMMANDED BY A THRALL".
 */
bool FCataclysmThrallBurnCommandedByAThrallTest::RunTest(const FString&)
{
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* Taken = Striker(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"), Take && Taken)
		|| !TestTrue(TEXT("set-up: Subjugate takes it"), Take->Possess()))
	{
		return false;
	}
	ACataclysmEnemyCharacter* ItsOwn = Striker(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByItsOwn = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByTaken = SourcesStruckCreature(World, FVector(80.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a creature for the taken one to command, and two to strike"),
				  ItsOwn && StruckByItsOwn && StruckByTaken))
	{
		return false;
	}
	ItsOwn->SetOwner(Taken);
	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	const float TookByItsOwn = SourcesBlowFrom(ItsOwn, StruckByItsOwn);
	SourcesBlowFrom(Taken, StruckByTaken);
	const FBurnOn ByItsOwn = BurnOn(StruckByItsOwn);
	const FBurnOn ByTaken = BurnOn(StruckByTaken);
	AddInfo(FString::Printf(TEXT("COMMANDED BY A THRALL: its creature's blow took %.3f, burn %.3f; the thrall's burn %.3f"),
							TookByItsOwn, ByItsOwn.PerTick, ByTaken.PerTick));

	TestTrue(TEXT("set-up: the creature's commander is the taken creature"),
			 UCataclysmCommand::CommanderOf(ItsOwn) == Taken);
	TestTrue(TEXT("set-up: its blow was dealt"), TookByItsOwn > 0.0f);
	TestEqual(TEXT("A CREATURE A TAKEN CREATURE COMMANDS SETS NOTHING ALIGHT"), ByItsOwn.PerTick, -1.0f);
	TestEqual(TEXT("CONTROL: THE TAKEN CREATURE'S OWN BLOW DOES"), ByTaken.PerTick, BurnAtLevelOne, 1.0e-3f);
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// TB5. A Summon Imp imp's burn grows with the level it was summoned at, from its swing and from its explosion.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallBurnImpTest,
	"Cataclysm.ThrallBurn.AnImpsBurnGrowsWithSummonImpsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Issue #2784, ruled 2026-11-22 (Q4) from the owner's answer of 2026-11-19 ("Without this, Summon Imp levels up but its
 * imps never hit harder because of it"): the burn an imp's swing lays, and the burn its explosion lays, are multiplied
 * by the level factor the imp was summoned with. They took none until this, because a burn is flat. One imp is
 * summoned at level 1 and, with Summon Imp raised to level 3, another. Each swings at a creature of its own, then
 * explodes beside another. At level 1 both burns tick 25 (THE CONTROL); at level 3 both tick 25 times 1.0567 squared.
 * The swing's burn credits Summon Imp, and the explosion's credits nothing, as the explosion does. Prints "IMP BURN".
 */
bool FCataclysmThrallBurnImpTest::RunTest(const FString&)
{
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Summon = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSummonImp) : nullptr;
	// TWO TO SWING AT, 3 AND 6 M OUT AS `ASummonedImpsBlowCreditsSummonImpAndIsScaledByItsLevel` PLACES ITS OWN, and TWO
	// 30 M OUT the other way to explode beside, past the 3 m of each explosion from the creatures the swings struck.
	ACataclysmEnemyCharacter* SwungAtByOne = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* SwungAtByThree = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* BesideOne = SourcesStruckCreature(World, FVector(-30.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* BesideThree = SourcesStruckCreature(World, FVector(0.0f, -30.0f * SourcesM, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Summon Imp, and four creatures"),
				  Summon && SwungAtByOne && SwungAtByThree && BesideOne && BesideThree))
	{
		return false;
	}
	ACataclysmMinion* AtOne = Summon->SummonOne();
	Player.State->SetSkillExperience(SourcesSummonImp, Levels::ExperienceToReach(3));
	ACataclysmMinion* AtThree = Summon->SummonOne();
	if (!TestTrue(TEXT("set-up: an imp summoned at level 1, and one at level 3, both burning what they hit"),
				  AtOne && AtThree && AtOne->bBurnsWhatItHits && AtThree->bBurnsWhatItHits))
	{
		return false;
	}
	SourcesSwingOf(AtOne, SwungAtByOne);
	SourcesSwingOf(AtThree, SwungAtByThree);
	AtOne->SetActorLocation(FVector(-29.0f * SourcesM, 0.0f, 0.0f));
	AtOne->Explode();
	AtThree->SetActorLocation(FVector(0.0f, -29.0f * SourcesM, 0.0f));
	AtThree->Explode();
	const FBurnOn SwingAtOne = BurnOn(SwungAtByOne);
	const FBurnOn SwingAtThree = BurnOn(SwungAtByThree);
	const FBurnOn BlastAtOne = BurnOn(BesideOne);
	const FBurnOn BlastAtThree = BurnOn(BesideThree);
	const float Factor = static_cast<float>(Levels::DamageFactor(3));
	AddInfo(FString::Printf(TEXT("IMP BURN: factors %.4f and %.4f; swing burns %.4f and %.4f, rows %s and %s; explosion "
								 "burns %.4f and %.4f, rows %s and %s"),
							AtOne->LevelFactorOnCreatures, AtThree->LevelFactorOnCreatures, SwingAtOne.PerTick,
							SwingAtThree.PerTick, *SwingAtOne.Row.ToString(), *SwingAtThree.Row.ToString(),
							BlastAtOne.PerTick, BlastAtThree.PerTick, *BlastAtOne.Row.ToString(),
							*BlastAtThree.Row.ToString()));

	TestEqual(TEXT("CONTROL: THE LEVEL 1 IMP'S SWING BURN TICKS 25"), SwingAtOne.PerTick, BurnAtLevelOne, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 3 IMP'S TICKS 25 TIMES 1.0567 SQUARED"), SwingAtThree.PerTick, BurnAtLevelOne * Factor,
			  1.0e-3f);
	TestEqual(TEXT("THE SWING'S BURN CREDITS SUMMON IMP"), SwingAtThree.Row, SourcesSummonImp);
	TestEqual(TEXT("CONTROL: THE LEVEL 1 IMP'S EXPLOSION BURN TICKS 25"), BlastAtOne.PerTick, BurnAtLevelOne, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 3 IMP'S EXPLOSION BURN TICKS 25 TIMES 1.0567 SQUARED"), BlastAtThree.PerTick,
			  BurnAtLevelOne * Factor, 1.0e-3f);
	TestTrue(TEXT("AND THE EXPLOSION'S BURN CREDITS NOTHING"), BlastAtThree.Row.IsNone());
	return true;
}

// ==========================================================================
// 2026-12-06: a thrall's blow rolls its commander's minion chances to apply an ailment, as an imp's does (issue #3184).
// ==========================================================================

namespace CataclysmThrallMinionChanceTest
{
	using namespace CataclysmSkillLevelSourcesTest;

	/**
	 * The real tables' rows for these passive nodes, as stat lines, with a Death weapon so the Necromancer tree is not
	 * dormant. The player here holds a Demonic Staff, which a passive allocation on its state would leave dormant, so the
	 * rows are read from the tables and handed to the commander whole, as `ApplyTo` hands them.
	 */
	TMap<FName, FCataclysmStatInputs> PassiveLinesFor(const TArray<TPair<const TCHAR*, int32>>& Nodes)
	{
		FCataclysmPassiveAllocation Allocation;
		for (const TPair<const TCHAR*, int32>& Each : Nodes)
		{
			Allocation.Add(FName(Each.Key), Each.Value);
		}
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Row : UCataclysmPassiveTree::ModifiersFor(
				 Allocation, UCataclysmPassiveTree::LoadNodeTable(), UCataclysmPassiveTree::LoadEffectTable(),
				 {FName(TEXT("Death"))}))
		{
			Lines.FindOrAdd(Row.Key).Modifiers = Row.Value;
		}
		return Lines;
	}

	/** What one +10 ring carrying this affix at its top tier and top roll grants, as stat lines. */
	TMap<FName, FCataclysmStatInputs> RingLinesFor(const TCHAR* Affix)
	{
		FCataclysmItem Ring;
		Ring.Base = FName(TEXT("Ring_Band"));
		// AT +10, A FINISHED PIECE. An affix's tier cells are its +0 values (issue #2883), which the upgrade multiplies
		// by 2.5 at +10 (`UCataclysmItemValues::AffixRangeAt`), so this ring gives more than the cell states.
		Ring.GearLevel = UCataclysmItemValues::MaxGearLevel;
		FCataclysmRolledAffix Rolled;
		Rolled.Affix = FName(Affix);
		Rolled.Tier = UCataclysmItemValues::MaxAffixTier;
		Rolled.Roll = 1.0f;
		Ring.Affixes.Add(Rolled);
		TMap<FName, FCataclysmStatInputs> Lines;
		for (const TPair<FName, TArray<FCataclysmStatModifier>>& Row : UCataclysmItemModifiers::ModifiersFor(
				 Ring, UCataclysmItemModifiers::LoadBaseTable(), UCataclysmDropRoll::LoadAffixTable()))
		{
			Lines.FindOrAdd(Row.Key).Modifiers = Row.Value;
		}
		return Lines;
	}

	/** Whether `Tag` runs on `Creature`, laid by `Laid`, crediting Subjugate's row as the thrall's own blow does. */
	bool RunsLaidBy(ACataclysmEnemyCharacter* Creature, const FGameplayTag& Tag, const AActor* Laid)
	{
		const FActiveGameplayEffect* Running = SourcesRunning(Creature, Tag);
		return Running
			&& (Running->Spec.GetContext().GetInstigator() == Laid || Running->Spec.GetContext().GetEffectCauser() == Laid)
			&& SourcesRowOf(Running) == SourcesSubjugate;
	}
}

// --------------------------------------------------------------------------------------------------------------------
// TM1. A thrall's blow lays Necrosis from its commander's Cold Hands; a creature that is no thrall's does not.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallMinionChanceColdHandsTest,
	"Cataclysm.ThrallMinionChance.AThrallsBlowLaysNecrosisFromItsCommandersColdHands",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player holds Cold Hands at 10 points, read from the real tables: a minion Necrosis chance of 40. A creature taken
 * by the Staff's Subjugate strikes a creature with the ailment roll pinned at 39, under 40: Necrosis runs on it, laid by
 * the thrall. With the roll pinned at 41, over 40, a second blow by the same thrall on another creature lays none, so it
 * is Cold Hands' 40 that decides. THE CONTROL: a creature of the same figures that nobody took strikes a third creature
 * at the roll of 39 and lays none. Prints "THRALL COLD HANDS".
 */
bool FCataclysmThrallMinionChanceColdHandsTest::RunTest(const FString&)
{
	using namespace CataclysmThrallMinionChanceTest;
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Necrosis = UCataclysmDebuffs::NecrosisTag();
	if (!TestTrue(TEXT("set-up: the Necrosis tag"), Necrosis.IsValid()))
	{
		return false;
	}

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* Taken = Striker(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"), Take && Taken)
		|| !TestTrue(TEXT("set-up: Subjugate takes it"), Take->Possess()))
	{
		return false;
	}
	// THE OTHERS ONLY NOW, past the skill's 15 m, so the take had one enemy within range to choose.
	ACataclysmEnemyCharacter* Free = Striker(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* UnderTheChance = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OverTheChance = SourcesStruckCreature(World, FVector(80.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByFree = SourcesStruckCreature(World, FVector(100.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a creature nobody took, and three to strike"),
				  Free && UnderTheChance && OverTheChance && StruckByFree))
	{
		return false;
	}
	UCataclysmAbilitySystemComponent* Commanders = Cast<UCataclysmAbilitySystemComponent>(Player.Abilities);
	if (!TestNotNull(TEXT("set-up: the player's ability system"), Commanders))
	{
		return false;
	}
	Commanders->SetStatInputs(PassiveLinesFor({{TEXT("Necromancer_basic_spine_004"), 10}}));
	const float Chance = UCataclysmAilments::MinionChancesFor(Player.Character, UCataclysmCommand::ThrallMinionTags())
							 .FindRef(FName(TEXT("Cataclysm.AilmentChance.Necrosis")));

	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	float TookUnder = 0.0f;
	float TookByFree = 0.0f;
	{
		const CataclysmTestWorld::FScopedAilmentRoll Under(39.0f);
		TookUnder = SourcesBlowFrom(Taken, UnderTheChance);
		TookByFree = SourcesBlowFrom(Free, StruckByFree);
	}
	float TookOver = 0.0f;
	{
		const CataclysmTestWorld::FScopedAilmentRoll Over(41.0f);
		TookOver = SourcesBlowFrom(Taken, OverTheChance);
	}
	AddInfo(FString::Printf(TEXT("THRALL COLD HANDS: the commander's minion Necrosis chance %.3f; the thrall's blows took "
								 "%.3f (roll 39) and %.3f (roll 41) and laid Necrosis %d and %d; the free creature's "
								 "took %.3f and laid %d"),
							Chance, TookUnder, TookOver, SourcesRunning(UnderTheChance, Necrosis) != nullptr,
							SourcesRunning(OverTheChance, Necrosis) != nullptr, TookByFree,
							SourcesRunning(StruckByFree, Necrosis) != nullptr));

	TestTrue(TEXT("set-up: the taken creature is commanded by the player"),
			 UCataclysmCommand::CommanderOf(Taken) == Player.Character);
	TestTrue(TEXT("set-up: every blow was dealt"), TookUnder > 0.0f && TookOver > 0.0f && TookByFree > 0.0f);
	TestEqual(TEXT("PREMISE: COLD HANDS AT 10 POINTS GIVES THE COMMANDER'S MINIONS A NECROSIS CHANCE OF 40"), Chance, 40.0f,
			  1.0e-3f);
	TestTrue(TEXT("A THRALL'S BLOW UNDER THE CHANCE LAYS NECROSIS, THE THRALL LAID IT, AND IT CREDITS SUBJUGATE"),
			 RunsLaidBy(UnderTheChance, Necrosis, Taken));
	TestNull(TEXT("AND ITS BLOW OVER THE CHANCE LAYS NONE"), SourcesRunning(OverTheChance, Necrosis));
	TestNull(TEXT("CONTROL: A CREATURE NOBODY TOOK LAYS NONE"), SourcesRunning(StruckByFree, Necrosis));
	return true;
}

// --------------------------------------------------------------------------------------------------------------------
// TM2. An affix's minion chance reaches a thrall's blow.
// --------------------------------------------------------------------------------------------------------------------
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmThrallMinionChanceAffixTest,
	"Cataclysm.ThrallMinionChance.AnAffixsMinionChanceReachesAThrallsBlow",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * The player holds what one +10 Ring carrying "Flat minion chance to bleed" at its top tier and top roll grants, read
 * from the real tables. The expected chance C is the row's T7 Max, a +0 figure (25 on 2026-12-06), times
 * `GearLevelMultiplier(10)`, rounded half up as `UpgradedWhole` rounds: 63. A creature taken by the Staff's Subjugate
 * strikes a creature with the ailment roll pinned at C - 1: a Bleed runs on it, laid by the thrall. THE CONTROLS: the
 * same thrall's blow on another creature with the roll pinned at C + 1 lays none, and a creature of the same figures
 * that nobody took lays none at C - 1. Prints "THRALL AFFIX".
 */
bool FCataclysmThrallMinionChanceAffixTest::RunTest(const FString&)
{
	using namespace CataclysmThrallMinionChanceTest;
	using namespace CataclysmThrallBurnTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	const UDataTable* Affixes = UCataclysmDropRoll::LoadAffixTable();
	const FCataclysmAffixRow* Row = Affixes ? Affixes->FindRow<FCataclysmAffixRow>(
											  FName(TEXT("Stat_Flat_minion_chance_to_bleed")), TEXT("test"), false)
											: nullptr;
	if (!TestTrue(TEXT("set-up: the Bleed tag"), Bleed.IsValid())
		|| !TestNotNull(TEXT("set-up: the affix is a row of the affix table. If missing, DT_Affixes may be older than "
							 "game/Data/Affixes.csv"),
						Row))
	{
		return false;
	}
	// THE FIGURE THE CODE SHOULD GIVE, from the tier cell rather than typed: the top roll is the band's top, and the
	// upgrade rounds a half up (`UCataclysmItemValues::UpgradedWhole`).
	int32 TopLow = 0;
	int32 TopHigh = 0;
	Row->TierRange(UCataclysmItemValues::MaxAffixTier, TopLow, TopHigh);
	const float Expected = FMath::FloorToFloat(
		static_cast<float>(TopHigh) * UCataclysmItemValues::GearLevelMultiplier(UCataclysmItemValues::MaxGearLevel)
		+ 0.5f);

	FSourcesPlayer Player = SourcesStaffPlayerIn(World, FVector::ZeroVector);
	UCataclysmSummonSkill* Take = Player.IsUsable() ? SourcesSummonSkillOfRow(Player.Abilities, SourcesSubjugate) : nullptr;
	ACataclysmEnemyCharacter* Taken = Striker(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the Staff's Subjugate, and a wounded creature"), Take && Taken)
		|| !TestTrue(TEXT("set-up: Subjugate takes it"), Take->Possess()))
	{
		return false;
	}
	// THE OTHERS ONLY NOW, past the skill's 15 m, so the take had one enemy within range to choose.
	ACataclysmEnemyCharacter* Free = Striker(World, FVector(40.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* UnderTheChance = SourcesStruckCreature(World, FVector(60.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* OverTheChance = SourcesStruckCreature(World, FVector(80.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* StruckByFree = SourcesStruckCreature(World, FVector(100.0f * SourcesM, 0.0f, 0.0f));
	UCataclysmAbilitySystemComponent* Commanders = Cast<UCataclysmAbilitySystemComponent>(Player.Abilities);
	if (!TestTrue(TEXT("set-up: a creature nobody took, three creatures to strike, and the player's ability system"),
				  Free && UnderTheChance && OverTheChance && StruckByFree && Commanders))
	{
		return false;
	}
	Commanders->SetStatInputs(RingLinesFor(TEXT("Stat_Flat_minion_chance_to_bleed")));
	const float Chance = UCataclysmAilments::MinionChancesFor(Player.Character, UCataclysmCommand::ThrallMinionTags())
							 .FindRef(FName(TEXT("Cataclysm.AilmentChance.Bleed")));

	const CataclysmTestWorld::FScopedCritRoll NeverCrits(100.0f);
	float TookUnder = 0.0f;
	float TookByFree = 0.0f;
	{
		const CataclysmTestWorld::FScopedAilmentRoll Under(Expected - 1.0f);
		TookUnder = SourcesBlowFrom(Taken, UnderTheChance);
		TookByFree = SourcesBlowFrom(Free, StruckByFree);
	}
	float TookOver = 0.0f;
	{
		const CataclysmTestWorld::FScopedAilmentRoll Over(Expected + 1.0f);
		TookOver = SourcesBlowFrom(Taken, OverTheChance);
	}
	AddInfo(FString::Printf(TEXT("THRALL AFFIX: the T7 band at +0 is %d to %d; expected %.3f at +10, the commander's "
								 "minion Bleed chance %.3f; the thrall's blows took %.3f (roll %.0f) and %.3f (roll %.0f) "
								 "and laid a Bleed %d and %d; the free creature's took %.3f and laid %d"),
							TopLow, TopHigh, Expected, Chance, TookUnder, Expected - 1.0f, TookOver, Expected + 1.0f, SourcesRunning(UnderTheChance, Bleed) != nullptr,
							SourcesRunning(OverTheChance, Bleed) != nullptr, TookByFree,
							SourcesRunning(StruckByFree, Bleed) != nullptr));

	TestTrue(TEXT("set-up: the taken creature is commanded by the player"),
			 UCataclysmCommand::CommanderOf(Taken) == Player.Character);
	TestTrue(TEXT("set-up: every blow was dealt to health"), TookUnder > 0.0f && TookOver > 0.0f && TookByFree > 0.0f);
	TestTrue(TEXT("set-up: the band's top is above nought"), TopHigh > 0);
	TestEqual(TEXT("PREMISE: THE +10 RING'S TOP ROLL GIVES THE MINIONS ITS T7 TOP TIMES 2.5, ROUNDED HALF UP"), Chance,
			  Expected, 1.0e-3f);
	TestTrue(TEXT("A THRALL'S BLOW UNDER THE AFFIX'S CHANCE LAYS A BLEED, THE THRALL LAID IT, AND IT CREDITS SUBJUGATE"),
			 RunsLaidBy(UnderTheChance, Bleed, Taken));
	TestNull(TEXT("CONTROL: ITS BLOW OVER THE CHANCE LAYS NONE"), SourcesRunning(OverTheChance, Bleed));
	TestNull(TEXT("CONTROL: A CREATURE NOBODY TOOK LAYS NONE"), SourcesRunning(StruckByFree, Bleed));
	return true;
}

// ==========================================================================
// The Saboteur rework's slice (a), 2026-12-02: what a War machine and a trap skill's trap earn. The owner's report from
// the playtest, "Bolt turret isn't gaining experience".
// ==========================================================================

namespace CataclysmSkillLevelSourcesTest
{
	const FName SourcesBoltTurret(TEXT("War_Crossbow_Special")); // the War Crossbow's Special
	const FName SourcesBallista(TEXT("War_Spear_Special")); // the War Spear's Special
	const FName SourcesIronFortress(TEXT("War_Spear_Ultimate")); // the War Spear's Ultimate
	const FName SourcesImpaler(TEXT("War_Spear_Heavy")); // the War Spear's Heavy, a trap skill

	/** The player's skill of class `TSkill` whose row is `Row`, or null. */
	template <typename TSkill>
	TSkill* SourcesSkillOfRow(UAbilitySystemComponent* Abilities, FName Row)
	{
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			TSkill* Skill = Cast<TSkill>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Skill;
			}
		}
		return nullptr;
	}

	/** The handle of the player's skill whose row is `Row`, for a press through the ability system. */
	FGameplayAbilitySpecHandle SourcesHandleOfRow(UAbilitySystemComponent* Abilities, FName Row)
	{
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
			if (Skill && Skill->SkillRow == Row)
			{
				return Spec.Handle;
			}
		}
		return FGameplayAbilitySpecHandle();
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesBoltTurretTest,
	"Cataclysm.SkillLevelSources.ABoltTurretsBlowCreditsBoltTurretAndIsScaledByItsLevel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A turret Bolt Turret places credits the skill with what its blow takes, and its blow grows with the skill's level,
 * READ ONCE WHEN IT WAS PLACED, as a summoned imp's does (`ASummonedImpsBlowCreditsSummonImpAndIsScaledByItsLevel`,
 * issue #2764 slice 2b, the owner's "Yes, they scale too"). The owner's report from the playtest, "Bolt turret isn't
 * gaining experience", the Saboteur rework's slice (a), 2026-12-02: `UCataclysmDeployableSkill::DeployOne` recorded
 * neither the row nor the factor on what it placed, so every machine's blow credited nothing and kept factor 1.
 *
 * The War Crossbow's own granted Bolt Turret, with its row, places each turret (`DeployOne`); each blow is dealt as the
 * imp test deals its swing (`AttackTarget`). The first turret is placed at level 1, the skill raised to level 3, and a
 * second placed: the second's blow takes 1.0567 squared times the first's, and the first's next blow, after the level,
 * takes what its first did.
 */
bool FCataclysmSkillLevelSourcesBoltTurretTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player =
		SourcesPlayerIn(World, FVector(0.0f, -10.0f * SourcesM, 0.0f), TEXT("War"), TEXT("Crossbow"));
	UCataclysmDeployableSkill* Turrets =
		Player.IsUsable() ? SourcesSkillOfRow<UCataclysmDeployableSkill>(Player.Abilities, SourcesBoltTurret) : nullptr;
	ACataclysmEnemyCharacter* AtOne = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtThree = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Later = SourcesStruckCreature(World, FVector(9.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the War Crossbow's Bolt Turret, and three creatures. If the "
					   "skill is missing, DT_WeaponSkills may be older than game/Data/WeaponSkills.csv"),
				  Turrets && AtOne && AtThree && Later))
	{
		return false;
	}

	ACataclysmMinion* First = Turrets->DeployOne(TEXT("BoltTurret"));
	Player.State->SetSkillExperience(SourcesBoltTurret, Levels::ExperienceToReach(3));
	ACataclysmMinion* Second = Turrets->DeployOne(TEXT("BoltTurret"));
	if (!TestTrue(TEXT("set-up: two turrets placed"), First && Second))
	{
		return false;
	}
	const float TookAtOne = SourcesSwingOf(First, AtOne);
	const float TookAtThree = SourcesSwingOf(Second, AtThree);
	const float TookLater = SourcesSwingOf(First, Later);

	AddInfo(FString::Printf(TEXT("BOLT TURRET BLOW: rows '%s' and '%s'; factors %.4f and %.4f; a blow took %.3f at level 1 "
								 "and %.3f at level 3 (x%.4f); the first turret's after the level %.3f; credited %.3f "
								 "and %.3f"),
							*First->SummoningSkillRow.ToString(), *Second->SummoningSkillRow.ToString(),
							First->LevelFactorOnCreatures, Second->LevelFactorOnCreatures, TookAtOne, TookAtThree,
							TookAtOne > 0.0f ? TookAtThree / TookAtOne : 0.0f, TookLater,
							SourcesCreditedTo(AtOne, SourcesBoltTurret), SourcesCreditedTo(AtThree, SourcesBoltTurret)));
	TestTrue(TEXT("set-up: each blow took health"), TookAtOne > 0.0f && TookAtThree > 0.0f && TookLater > 0.0f);
	TestEqual(TEXT("A TURRET BOLT TURRET PLACED CARRIES ITS ROW"), First->SummoningSkillRow, SourcesBoltTurret);
	TestEqual(TEXT("THE LEVEL 1 TURRET'S BLOW IS CREDITED TO BOLT TURRET"), SourcesCreditedTo(AtOne, SourcesBoltTurret),
			  TookAtOne, 1.0e-3f);
	TestEqual(TEXT("AND THE LEVEL 3 TURRET'S"), SourcesCreditedTo(AtThree, SourcesBoltTurret), TookAtThree, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 3 TURRET'S BLOW IS 1.0567 SQUARED TIMES THE LEVEL 1 TURRET'S"),
			  TookAtOne > 0.0f ? TookAtThree / TookAtOne : 0.0f, static_cast<float>(Levels::DamageFactor(3)), 1.0e-3f);
	TestEqual(TEXT("A TURRET PLACED BEFORE THE LEVEL KEEPS THE FACTOR IT WAS PLACED WITH"), TookLater, TookAtOne,
			  1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesBoltTurretBleedTest,
	"Cataclysm.SkillLevelSources.ABoltTurretsBlowLaysBleedSizedByItsLevelAndCreditingBoltTurret",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A turret Bolt Turret places lays Bleed with its blow, as its sentence says ("dealing damage and applying bleed on each
 * hit") and its row states (`Effect=Bleed`). The Saboteur rework's slice (a), 2026-12-02: `DeployOne` taught its machines
 * nothing, so the turret never bled anything. Laid AS A SUMMONED IMP LAYS ITS BURN, the slice's judgement, accepted by the
 * coordinating session the same day: the Status Effects table's figure (`DoT_Bleed`, 20 a second, at the one-second base
 * tick a minion's damage over time keeps, since none of its applier's stats reach it), multiplied on a creature by the
 * turret's `LevelFactorOnCreatures`, and crediting the row that placed it (`SummoningSkillRow`), so its ticks earn Bolt
 * Turret experience as the blow does.
 *
 * A SECOND BLOW ON A CREATURE ALREADY BLEEDING, AS `ApplyDamageOverTime` RULES IT TODAY and this slice leaves it: the
 * strongest application wins (issue #1503), and an equal or weaker one leaves the running bleed's figure alone and only
 * refreshes how long it runs; the table states Bleed as "One stack only". So the level 1 turret's blow on the creature
 * the level 3 turret bled leaves the level 3 figure running, which the last check holds.
 */
bool FCataclysmSkillLevelSourcesBoltTurretBleedTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player =
		SourcesPlayerIn(World, FVector(0.0f, -10.0f * SourcesM, 0.0f), TEXT("War"), TEXT("Crossbow"));
	UCataclysmDeployableSkill* Turrets =
		Player.IsUsable() ? SourcesSkillOfRow<UCataclysmDeployableSkill>(Player.Abilities, SourcesBoltTurret) : nullptr;
	ACataclysmEnemyCharacter* AtOne = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* AtThree = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	if (!TestTrue(TEXT("set-up: a possessed player holding the War Crossbow's Bolt Turret, two creatures and the Bleed "
					   "tag. If the skill is missing, DT_WeaponSkills may be older than game/Data/WeaponSkills.csv"),
				  Turrets && AtOne && AtThree && Bleed.IsValid()))
	{
		return false;
	}

	ACataclysmMinion* First = Turrets->DeployOne(TEXT("BoltTurret"));
	Player.State->SetSkillExperience(SourcesBoltTurret, Levels::ExperienceToReach(3));
	ACataclysmMinion* Second = Turrets->DeployOne(TEXT("BoltTurret"));
	if (!TestTrue(TEXT("set-up: two turrets placed, at levels 1 and 3"), First && Second))
	{
		return false;
	}
	TestFalse(TEXT("CONTROL: NEITHER CREATURE BLEEDS BEFORE A BLOW"),
			  SourcesRunning(AtOne, Bleed) != nullptr || SourcesRunning(AtThree, Bleed) != nullptr);

	const float TookAtOne = SourcesSwingOf(First, AtOne);
	const float TookAtThree = SourcesSwingOf(Second, AtThree);
	const float TickAtOne = SourcesPerTickOf(SourcesRunning(AtOne, Bleed));
	const float TickAtThree = SourcesPerTickOf(SourcesRunning(AtThree, Bleed));
	const FName RowAtOne = SourcesRowOf(SourcesRunning(AtOne, Bleed));
	const FName RowAtThree = SourcesRowOf(SourcesRunning(AtThree, Bleed));
	const float Table = UCataclysmSkillEffects::BleedNumbers().FlatDamagePerTick;
	AddInfo(FString::Printf(TEXT("BOLT TURRET BLEED: blows took %.3f and %.3f; the table's %.3f a tick; bleeds %.4f and "
								 "%.4f a tick (factors %.4f and %.4f); rows '%s' and '%s'"),
							TookAtOne, TookAtThree, Table, TickAtOne, TickAtThree, First->LevelFactorOnCreatures,
							Second->LevelFactorOnCreatures, *RowAtOne.ToString(), *RowAtThree.ToString()));

	TestTrue(TEXT("set-up: each blow landed and took health"), TookAtOne > 0.0f && TookAtThree > 0.0f);
	TestEqual(TEXT("CONTROL: THE TABLE STATES 20 A TICK"), Table, 20.0f, 1.0e-3f);
	TestEqual(TEXT("A TURRET WAS TAUGHT ONE DAMAGE OVER TIME, AND IT IS BLEED"),
			  First->DamageOverTimeTagsItsBlowsLay.Num() == 1 && First->DamageOverTimeTagsItsBlowsLay[0] == Bleed, true);
	TestEqual(TEXT("THE LEVEL 1 TURRET'S BLOW LAYS BLEED AT THE TABLE'S FIGURE TIMES ITS FACTOR"), TickAtOne,
			  Table * First->LevelFactorOnCreatures, 1.0e-3f);
	TestEqual(TEXT("THE LEVEL 3 TURRET'S AT THE TABLE'S FIGURE TIMES ITS FACTOR, 1.0567 SQUARED"), TickAtThree,
			  Table * static_cast<float>(Levels::DamageFactor(3)), 1.0e-3f);
	TestEqual(TEXT("THE BLEED CREDITS BOLT TURRET"), RowAtOne, SourcesBoltTurret);
	TestEqual(TEXT("AND THE LEVEL 3 TURRET'S"), RowAtThree, SourcesBoltTurret);

	// A SECOND, WEAKER APPLICATION, from the level 1 turret on the creature the level 3 one bled: the stronger stays.
	SourcesSwingOf(First, AtThree);
	TestEqual(TEXT("A WEAKER SECOND BLEED LEAVES THE STRONGER ONE'S FIGURE RUNNING"),
			  SourcesPerTickOf(SourcesRunning(AtThree, Bleed)), TickAtThree, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesBoltTurretShieldTest,
	"Cataclysm.SkillLevelSources.ABoltTurretsBlowLaysNoBleedThroughAStandingEnergyShield",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A TURRET'S BLEED NEEDS A BLOW THAT REACHED HEALTH, as a player's does: "bleed should be the only ailment that doesn't
 * apply against energy shield" (the owner, 2026-11-26). Issue #3072: the turret laid its bleed through
 * `ApplyDamageOverTime` directly and never asked `UCataclysmAilments::BlowCanCarryABleed`, so a blow an energy shield
 * swallowed whole still bled the creature behind it.
 *
 * THREE CREATURES, ONE LEVEL 1 TURRET. One with no shield bleeds (the control that the turret bleeds at all). One with a
 * 100,000 shield loses no health to the blow and does not bleed. One with a shield of 1, which the blow breaks through,
 * loses health and bleeds: the rule is that the blow reached health, not that the creature has a shield.
 */
bool FCataclysmSkillLevelSourcesBoltTurretShieldTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player =
		SourcesPlayerIn(World, FVector(0.0f, -10.0f * SourcesM, 0.0f), TEXT("War"), TEXT("Crossbow"));
	UCataclysmDeployableSkill* Turrets =
		Player.IsUsable() ? SourcesSkillOfRow<UCataclysmDeployableSkill>(Player.Abilities, SourcesBoltTurret) : nullptr;
	ACataclysmEnemyCharacter* Bare = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Shielded = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* Thin = SourcesStruckCreature(World, FVector(9.0f * SourcesM, 0.0f, 0.0f));
	const FGameplayTag Bleed = UCataclysmDebuffs::BleedTag();
	if (!TestTrue(TEXT("set-up: a possessed player holding the War Crossbow's Bolt Turret, three creatures and the "
					   "Bleed tag. If the skill is missing, DT_WeaponSkills may be older than game/Data/WeaponSkills.csv"),
				  Turrets && Bare && Shielded && Thin && Bleed.IsValid()))
	{
		return false;
	}

	// THE MAXIMUM FIRST AND THE CURRENT SECOND: the vital set clamps the shield to its maximum.
	const auto GiveShield = [](ACataclysmEnemyCharacter* Creature, float Shield)
	{
		UAbilitySystemComponent* System = Creature->GetAbilitySystemComponent();
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute(), Shield);
		System->SetNumericAttributeBase(UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(), Shield);
	};
	const auto ShieldOf = [](ACataclysmEnemyCharacter* Creature)
	{
		return Creature->GetAbilitySystemComponent()->GetNumericAttribute(
			UCataclysmVitalAttributeSet::GetEnergyShieldAttribute());
	};
	GiveShield(Shielded, 100'000.0f);
	GiveShield(Thin, 1.0f);

	ACataclysmMinion* Turret = Turrets->DeployOne(TEXT("BoltTurret"));
	if (!TestNotNull(TEXT("set-up: a turret placed"), Turret))
	{
		return false;
	}
	TestTrue(TEXT("set-up: the turret was taught Bleed"), Turret->DamageOverTimeTagsItsBlowsLay.Contains(Bleed));

	const float ShieldBefore = ShieldOf(Shielded);
	const float TookBare = SourcesSwingOf(Turret, Bare);
	const float TookShielded = SourcesSwingOf(Turret, Shielded);
	const float TookThin = SourcesSwingOf(Turret, Thin);
	const float ShieldTaken = ShieldBefore - ShieldOf(Shielded);
	AddInfo(FString::Printf(TEXT("BOLT TURRET THROUGH A SHIELD: health taken %.3f (no shield), %.3f (100,000 shield, "
								 "which took %.3f), %.3f (shield of 1); bleeding: %d, %d, %d"),
							TookBare, TookShielded, ShieldTaken, TookThin, SourcesRunning(Bare, Bleed) != nullptr,
							SourcesRunning(Shielded, Bleed) != nullptr, SourcesRunning(Thin, Bleed) != nullptr));

	TestTrue(TEXT("CONTROL: THE BLOW ON THE CREATURE WITH NO SHIELD TOOK HEALTH"), TookBare > 0.0f);
	TestTrue(TEXT("CONTROL: AND IT BLEEDS"), SourcesRunning(Bare, Bleed) != nullptr);

	TestEqual(TEXT("PREMISE: THE 100,000 SHIELD TOOK THE WHOLE BLOW, AND HEALTH LOST NOTHING"), TookShielded, 0.0f,
			  1.0e-3f);
	TestTrue(TEXT("PREMISE: THE BLOW LANDED ON THE SHIELD"), ShieldTaken > 0.0f);
	TestTrue(TEXT("A BLOW THE SHIELD SWALLOWED WHOLE LAYS NO BLEED"), SourcesRunning(Shielded, Bleed) == nullptr);

	TestTrue(TEXT("CONTROL: THE BLOW BROKE THE SHIELD OF 1 AND TOOK HEALTH"), TookThin > 0.0f);
	TestTrue(TEXT("CONTROL: A BLOW THAT BROKE THROUGH A SHIELD BLEEDS, SO THE RULE IS HEALTH REACHED, NOT A SHIELD HELD"),
			 SourcesRunning(Thin, Bleed) != nullptr);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesSpearMachinesTest,
	"Cataclysm.SkillLevelSources.TheBallistaAndIronFortresssMachinesCreditTheSkillThatPlacedThem",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * EVERY MACHINE A DEPLOYABLE SKILL PLACES, and not only Bolt Turret's: Ballista's ballista credits Ballista, and Iron
 * Fortress's ballista and its spike trap each credit Iron Fortress, though Ballista places the same type. The Saboteur
 * rework's slice (a), 2026-12-02, the coordinating session's "for every machine a Deployable skill makes". The War
 * Spear's own granted skills, each machine placed by `DeployOne` and each blow dealt by `AttackTarget`, on a creature of
 * its own.
 */
bool FCataclysmSkillLevelSourcesSpearMachinesTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesPlayerIn(World, FVector(0.0f, -10.0f * SourcesM, 0.0f), TEXT("War"), TEXT("Spear"));
	UCataclysmDeployableSkill* Ballista =
		Player.IsUsable() ? SourcesSkillOfRow<UCataclysmDeployableSkill>(Player.Abilities, SourcesBallista) : nullptr;
	UCataclysmDeployableSkill* Fortress =
		Player.IsUsable() ? SourcesSkillOfRow<UCataclysmDeployableSkill>(Player.Abilities, SourcesIronFortress) : nullptr;
	ACataclysmEnemyCharacter* ByBallista = SourcesStruckCreature(World, FVector(3.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* ByFortsBallista = SourcesStruckCreature(World, FVector(6.0f * SourcesM, 0.0f, 0.0f));
	ACataclysmEnemyCharacter* BySpikes = SourcesStruckCreature(World, FVector(9.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the War Spear's Ballista and Iron Fortress, and three "
					   "creatures. If a skill is missing, DT_WeaponSkills may be older than game/Data/WeaponSkills.csv"),
				  Ballista && Fortress && ByBallista && ByFortsBallista && BySpikes))
	{
		return false;
	}

	ACataclysmMinion* Placed = Ballista->DeployOne(TEXT("Ballista"));
	ACataclysmMinion* FortsBallista = Fortress->DeployOne(TEXT("Ballista"));
	ACataclysmMinion* Spikes = Fortress->DeployOne(TEXT("SpikeTrap"));
	if (!TestTrue(TEXT("set-up: a ballista from each skill and a spike trap from Iron Fortress"),
				  Placed && FortsBallista && Spikes))
	{
		return false;
	}
	// A BALLISTA UNFOLDS BEFORE IT SHOOTS, AND IRON FORTRESS'S ARE "FULLY ARMED IMMEDIATELY" (2026-12-23).
	TestTrue(TEXT("BALLISTA'S STILL UNFOLDS"), Placed->IsStillRising());
	TestFalse(TEXT("IRON FORTRESS'S IS READY AT ONCE, AS ITS TEXT SAYS"), FortsBallista->IsStillRising());
	const float TookByBallista = SourcesSwingOf(Placed, ByBallista);
	const float TookByFortsBallista = SourcesSwingOf(FortsBallista, ByFortsBallista);
	const float TookBySpikes = SourcesSwingOf(Spikes, BySpikes);

	AddInfo(FString::Printf(TEXT("SPEAR MACHINES: rows '%s', '%s', '%s'; took %.3f, %.3f, %.3f; credited %.3f, %.3f, %.3f"),
							*Placed->SummoningSkillRow.ToString(), *FortsBallista->SummoningSkillRow.ToString(),
							*Spikes->SummoningSkillRow.ToString(), TookByBallista, TookByFortsBallista, TookBySpikes,
							SourcesCreditedTo(ByBallista, SourcesBallista),
							SourcesCreditedTo(ByFortsBallista, SourcesIronFortress),
							SourcesCreditedTo(BySpikes, SourcesIronFortress)));
	TestTrue(TEXT("set-up: each blow took health"),
			 TookByBallista > 0.0f && TookByFortsBallista > 0.0f && TookBySpikes > 0.0f);
	TestEqual(TEXT("BALLISTA'S BALLISTA'S BLOW IS CREDITED TO BALLISTA"), SourcesCreditedTo(ByBallista, SourcesBallista),
			  TookByBallista, 1.0e-3f);
	TestEqual(TEXT("IRON FORTRESS'S BALLISTA'S IS CREDITED TO IRON FORTRESS"),
			  SourcesCreditedTo(ByFortsBallista, SourcesIronFortress), TookByFortsBallista, 1.0e-3f);
	TestEqual(TEXT("AND NOTHING OF IT TO BALLISTA"), SourcesCreditedTo(ByFortsBallista, SourcesBallista), 0.0f);
	TestEqual(TEXT("IRON FORTRESS'S SPIKE TRAP'S IS CREDITED TO IRON FORTRESS"),
			  SourcesCreditedTo(BySpikes, SourcesIronFortress), TookBySpikes, 1.0e-3f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmSkillLevelSourcesTrapSkillTest,
	"Cataclysm.SkillLevelSources.ATrapSkillsTrapCreditsItsSkill",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A TRAP SKILL'S TRAP CREDITS THE SKILL THAT PLACED IT. The Saboteur rework's slice (a), 2026-12-02: the coordinating
 * session asked whether the traps a trap skill places (`ACataclysmMinion::PlaceRowTrap`: Proximity Mine, Bolt Trap, Gut
 * Wire, Impaler, Snare Line) credit their skill, as the War machines did not. Such a trap holds its skill's row with the
 * row's name (`UCataclysmSkillTemplate::RowForItsTrap`), and its triggering casts that row in the player's name, which
 * slice 2a of issue #2764 credits. The War Spear's own granted Impaler, pressed through the ability system, places the
 * trap at the player's feet; a creature beside it triggers it.
 */
bool FCataclysmSkillLevelSourcesTrapSkillTest::RunTest(const FString&)
{
	using namespace CataclysmSkillLevelSourcesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	FSourcesPlayer Player = SourcesPlayerIn(World, FVector::ZeroVector, TEXT("War"), TEXT("Spear"));
	const FGameplayAbilitySpecHandle Impaler =
		Player.IsUsable() ? SourcesHandleOfRow(Player.Abilities, SourcesImpaler) : FGameplayAbilitySpecHandle();
	ACataclysmEnemyCharacter* Struck = SourcesStruckCreature(World, FVector(1.0f * SourcesM, 0.0f, 0.0f));
	if (!TestTrue(TEXT("set-up: a possessed player holding the War Spear's Impaler, and a creature. If the skill is "
					   "missing, DT_WeaponSkills may be older than game/Data/WeaponSkills.csv"),
				  Impaler.IsValid() && Struck))
	{
		return false;
	}
	Player.Abilities->TryActivateAbility(Impaler);
	const TArray<ACataclysmMinion*> Traps = ACataclysmMinion::SkillTrapsOf(Player.Character);
	if (!TestEqual(TEXT("set-up: the press placed one trap"), Traps.Num(), 1))
	{
		return false;
	}
	const float Before = SourcesHealthOf(Struck);
	const bool bTriggered = Traps[0]->TriggerSkillTrap(Struck);
	const float Took = Before - SourcesHealthOf(Struck);

	AddInfo(FString::Printf(TEXT("IMPALER'S TRAP: triggered %s; took %.3f; credited %.3f to '%s'; rows credited %d"),
							bTriggered ? TEXT("yes") : TEXT("no"), Took, SourcesCreditedTo(Struck, SourcesImpaler),
							*SourcesImpaler.ToString(), Struck->GetHealthRemovedBySkill().Num()));
	TestTrue(TEXT("set-up: the creature triggered it"), bTriggered);
	TestTrue(TEXT("set-up: its cast took health"), Took > 0.0f);
	TestEqual(TEXT("THE TRAP'S CAST IS CREDITED TO IMPALER"), SourcesCreditedTo(Struck, SourcesImpaler), Took, 1.0e-3f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
