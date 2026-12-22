// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmDetonation.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmSkillLevels.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Player/CataclysmPlayerState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * What a hit takes from the skill that struck it, 2026-12-22: the skill's own tags reach the critical strike roll, and the
 * skill's level reaches the ground a detonation leaves once, not twice (issue #3497).
 */
namespace CataclysmHitCarriesItsSkillTest
{
	constexpr float Metre = 100.0f;

	/** A possessed player in a world of its own, carrying a damage type's starting weapon. */
	struct FStrikingPlayer
	{
		UWorld* World = nullptr;
		ACataclysmPlayerState* State = nullptr;
		ACataclysmPlayerCharacter* Character = nullptr;
		UCataclysmAbilitySystemComponent* System = nullptr;

		FStrikingPlayer(const TCHAR* Weapon, const TCHAR* DamageType)
		{
			World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
			State = World ? World->SpawnActor<ACataclysmPlayerState>() : nullptr;
			APlayerController* Controller = World ? World->SpawnActor<APlayerController>() : nullptr;
			Character = World ? World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator)
							  : nullptr;
			if (State && Controller && Character)
			{
				State->SetCreationChoice(FName(Weapon), FName(DamageType));
				Controller->SetPlayerState(State);
				Controller->Possess(Character);
				System = State->GetCataclysmAbilitySystemComponent();
			}
		}

		~FStrikingPlayer()
		{
			if (World)
			{
				World->DestroyWorld(/*bInformEngineOfWorld=*/false);
			}
		}
	};

	/** A creature with much health and no defence. */
	ACataclysmEnemyCharacter* PlainCreature(UWorld* World, const FVector& Where)
	{
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Creature))
		{
			Creature->SetHealth(1000000.0f);
			Creature->SetArmour(0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetEvasionAttribute(), 0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetBlockChanceAttribute(), 0.0f);
			Theirs->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
		}
		return Creature;
	}

	float HealthLeft(const AActor* Creature)
	{
		const UAbilitySystemComponent* Theirs = UCataclysmTargeting::AbilitySystemOf(Creature);
		return Theirs ? Theirs->GetNumericAttribute(UCataclysmVitalAttributeSet::GetHealthAttribute()) : -1.0f;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitCarriesItsSkillCritTest,
	"Cataclysm.CritAsksTheSkill.BladeOnArrivalAndSoulShatterRaiseTheChanceOfARealHit",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A real character holding Blade on Arrival (Shadow) at 5 points, and one holding Soul Shatter (Soul Collector) at 5,
 * through the real rows. The critical strike roll is pinned half way between the chance without the node and with it. A
 * movement skill's hit is then critical under the first, and the hit of a use that spent Fervour under the second. THE
 * CONTROL: the same hit without that tag is not.
 */
bool FCataclysmHitCarriesItsSkillCritTest::RunTest(const FString&)
{
	using namespace CataclysmHitCarriesItsSkillTest;

	IConsoleVariable* Roll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.CritRoll"));
	if (!TestNotNull(TEXT("set-up: the critical strike roll can be pinned"), Roll))
	{
		return false;
	}
	const float RollBefore = Roll->GetFloat();
	ON_SCOPE_EXIT { Roll->Set(RollBefore, ECVF_SetByConsole); };

	struct FCase
	{
		const TCHAR* Name;
		const TCHAR* Start;
		const TCHAR* Node;
		const TCHAR* Tag;
	};
	const FCase Cases[] = {
		{TEXT("Blade on Arrival"), TEXT("Shadow_basic_spine_000"), TEXT("Shadow_basic_c_a2"), TEXT("Slot.Movement")},
		{TEXT("Soul Shatter"), TEXT("SoulCollector_basic_spine_000"), TEXT("SoulCollector_basic_d_a1"),
		 TEXT("Use.SpentFervour")},
	};
	for (const FCase& Case : Cases)
	{
		const FStrikingPlayer Player(TEXT("Dagger"), TEXT("Death"));
		if (!TestNotNull(TEXT("set-up: a possessed player"), Player.System))
		{
			return false;
		}
		Player.State->SetLevelAndExperience(30, 0);
		FCataclysmPassiveAllocation Allocation;
		Allocation.Add(FName(Case.Start), 1);
		Allocation.Add(FName(Case.Node), 5);
		Player.State->SetPassiveAllocation(Allocation, TArray<FName>());
		Player.Character->GetEquipment()->RefreshAttributes(Player.System);

		FGameplayTagContainer Plain;
		Plain.AddTag(FGameplayTag::RequestGameplayTag(FName(TEXT("Type.Melee")), /*ErrorIfNotFound=*/false));
		FGameplayTagContainer Reached = Plain;
		Reached.AddTag(FGameplayTag::RequestGameplayTag(FName(Case.Tag), /*ErrorIfNotFound=*/false));

		ACataclysmEnemyCharacter* Creature = PlainCreature(Player.World, FVector(2.0f * Metre, 0.0f, 0.0f));
		const auto ChanceWith = [&Player, Creature](const FGameplayTagContainer& Tags)
		{
			return Player.System->StatForSkill(
				FName(TEXT("crit_chance")), Tags,
				Player.System->GetNumericAttribute(UCataclysmCombatAttributeSet::GetCritChanceAttribute()), -1.0f,
				FCataclysmBlowContext(), -1.0f, 2.0f, false, Creature);
		};
		const float Without = ChanceWith(Plain);
		const float With = ChanceWith(Reached);
		if (!TestTrue(*FString::Printf(TEXT("set-up: %s raises the chance of a skill it reaches (%.3f to %.3f)"), Case.Name,
									   Without, With),
					  Without > 0.0f && With > Without + 0.01f))
		{
			return false;
		}
		Roll->Set((Without + With) / 2.0f, ECVF_SetByConsole);

		const auto IsCritical = [this, &Player, Creature](const FGameplayTagContainer& Tags)
		{
			FCataclysmDamageResult Result;
			const float Sent = UCataclysmSkillEffects::ApplyHit(Player.Character, Creature, 100.0f, Tags,
																 FCataclysmHitDelivery(), &Result);
			TestTrue(TEXT("set-up: the hit was dealt"), Sent > 0.0f);
			return Result.bWasCritical;
		};
		TestFalse(*FString::Printf(TEXT("%s: CONTROL: a hit it does not reach is not critical"), Case.Name),
				  IsCritical(Plain));
		TestTrue(*FString::Printf(TEXT("**%s: a hit it reaches is critical**"), Case.Name), IsCritical(Reached));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmHitCarriesItsSkillRotTest,
	"Cataclysm.RotAtSkillLevel.TheGroundADetonationLeavesCountsTheSkillsLevelOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Lingering Rot at 10% behind a skill at level 20. One detonation hits a creature: the ground takes a tenth of what the
 * blast took from it, each second. Another, 100 metres away, hits nobody, and a creature put into its ground loses the same
 * each second as the first. Until 2026-12-22 the first lost 2.85 times that.
 */
bool FCataclysmHitCarriesItsSkillRotTest::RunTest(const FString&)
{
	using namespace CataclysmHitCarriesItsSkillTest;

	const FStrikingPlayer Player(TEXT("Greataxe"), TEXT("Demonic"));
	if (!TestNotNull(TEXT("set-up: a possessed player"), Player.System))
	{
		return false;
	}
	const FName SkillRow(TEXT("Demonic_Greataxe_Heavy"));
	Player.State->SetLevelAndExperience(80, 0);
	Player.State->SetSkillExperience(SkillRow, UCataclysmSkillLevels::ExperienceToReach(20));
	UCataclysmSkillTemplate* Skill = nullptr;
	for (const FGameplayAbilitySpec& Spec : Player.System->GetActivatableAbilities())
	{
		UCataclysmSkillTemplate* Each = Cast<UCataclysmSkillTemplate>(Spec.GetPrimaryInstance());
		if (Each && Each->SkillRow == SkillRow)
		{
			Skill = Each;
		}
	}
	if (!TestNotNull(TEXT("set-up: the starting Greataxe's Heavy skill"), Skill)
		|| !TestTrue(TEXT("set-up: at a level worth more than twice its damage"),
					 UCataclysmSkillLevels::LevelFactorOf(Skill) > 2.0))
	{
		return false;
	}

	TMap<FName, FCataclysmStatInputs> Lines;
	for (const TPair<const TCHAR*, float>& Each : {TPair<const TCHAR*, float>(UCataclysmDetonation::RotSecondsStat, 4.0f),
												   TPair<const TCHAR*, float>(UCataclysmDetonation::RotPercentStat, 10.0f)})
	{
		FCataclysmStatModifier Row;
		Row.Bucket = ECataclysmStatBucket::Flat;
		Row.Source = ECataclysmModifierSource::PassiveKeystone;
		Row.Value = Each.Value;
		Lines.FindOrAdd(FName(Each.Key)).Modifiers.Add(Row);
	}
	Player.System->SetStatInputs(MoveTemp(Lines));
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
	Player.System->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetCritChanceAttribute(), 0.0f);

	// ONE DETONATION AT `Where`, answering the ground it left.
	const auto DetonateAt = [&Player, Skill](const FVector& Where) -> ACataclysmGroundZone*
	{
		ACataclysmMinion* Imp =
			ACataclysmMinion::Spawn(Player.Character, Where, 20.0f, /*bBurns=*/false, FString(TEXT("Imp")));
		if (!Imp)
		{
			return nullptr;
		}
		Imp->RecordExplosionRadius(3.0f * Metre);
		UCataclysmDetonation::Detonate(Imp, Skill, 100.0f, /*bMaySpread=*/false, nullptr);
		for (TActorIterator<ACataclysmGroundZone> Zone(Player.World); Zone; ++Zone)
		{
			if (IsValid(*Zone) && FVector::Dist2D(Zone->GetActorLocation(), Where) < 10.0)
			{
				return *Zone;
			}
		}
		return nullptr;
	};
	const auto LostToASweepOf = [](ACataclysmGroundZone* Zone, const AActor* Creature)
	{
		const float Before = HealthLeft(Creature);
		Zone->Sweep();
		return Before - HealthLeft(Creature);
	};

	const FVector Near(20.0f * Metre, 0.0f, 0.0f);
	ACataclysmEnemyCharacter* Struck = PlainCreature(Player.World, Near);
	const float Before = HealthLeft(Struck);
	ACataclysmGroundZone* UnderTheStruck = DetonateAt(Near);
	const float Blast = Before - HealthLeft(Struck);

	const FVector Far(120.0f * Metre, 0.0f, 0.0f);
	ACataclysmGroundZone* UnderNobody = DetonateAt(Far);
	if (!TestTrue(TEXT("set-up: the first detonation hurt its creature"), Blast > 0.0f)
		|| !TestTrue(TEXT("set-up: each detonation left its ground"),
					 UnderTheStruck && UnderNobody && UnderTheStruck != UnderNobody))
	{
		return false;
	}
	ACataclysmEnemyCharacter* CameLater = PlainCreature(Player.World, Far);

	const float FromTheFirst = LostToASweepOf(UnderTheStruck, Struck);
	const float FromTheSecond = LostToASweepOf(UnderNobody, CameLater);
	AddInfo(FString::Printf(TEXT("ROT: the blast took %.2f; its ground takes %.2f a second, and the other's %.2f"), Blast,
							FromTheFirst, FromTheSecond));
	TestEqual(TEXT("**the ground takes a tenth of what the blast took, each second**"), FromTheFirst, Blast * 0.1f,
			  Blast * 0.002f);
	TestEqual(TEXT("and as much where the blast hit nobody"), FromTheSecond, FromTheFirst, Blast * 0.002f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
