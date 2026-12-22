// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmDamageCalculation.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * What a debuff that lowers a figure does to a real creature, which has one resistance and not a player's eight.
 *
 * ON `ACataclysmEnemyCharacter` AND NOT ON A STAND-IN WITH EVERY SET. Until 2026-12-21 a Shred laid by a skill put its
 * name on a creature and lowered nothing, because it looked for the skill's own type among the eight. The tests of it
 * struck a bare actor that had been given the eight, so they passed.
 */
namespace CataclysmDebuffsOnACreatureTest
{
	/** A creature a few metres from the last one, with 40 of its one resistance and 100 attack damage. */
	ACataclysmEnemyCharacter* CreatureNumber(UWorld* World, int32 Number, ECataclysmTeam Team = ECataclysmTeam::Monsters)
	{
		FActorSpawnParameters Spawn;
		Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		ACataclysmEnemyCharacter* Made = World->SpawnActor<ACataclysmEnemyCharacter>(
			FVector(400.0f * Number, 0.0f, 0.0f), FRotator::ZeroRotator, Spawn);
		if (Made)
		{
			Made->SetGenericTeamId(UCataclysmTeams::IdFor(Team));
			UAbilitySystemComponent* Its = Made->GetAbilitySystemComponent();
			Its->SetNumericAttributeBase(UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 40.0f);
			Its->SetNumericAttributeBase(UCataclysmCombatAttributeSet::GetAttackDamageAttribute(), 100.0f);
		}
		return Made;
	}

	float ResistanceOf(const ACataclysmEnemyCharacter* Creature)
	{
		return Creature->GetAbilitySystemComponent()->GetNumericAttribute(
			UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute());
	}

	/** How long the effect of this name still runs on it, or 0. */
	float SecondsLeftOn(const ACataclysmEnemyCharacter* Creature, const FGameplayTag& Tag)
	{
		float Longest = 0.0f;
		for (const float Seconds : Creature->GetAbilitySystemComponent()->GetActiveEffectsTimeRemaining(
				 FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(Tag))))
		{
			Longest = FMath::Max(Longest, Seconds);
		}
		return Longest;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmShredOnACreatureTest,
	"Cataclysm.DebuffsOnACreature.EverySkillRowThatStatesAShredLowersACreaturesOneResistance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * Every row of the skill table that states a Shred, laid as `UCataclysmSkillTemplate::ApplyNamedEffectsTo` lays it: with
 * the row's own size and the damage type of the row's own tags. A creature of 40 resistance keeps 40 less that size.
 *
 * THE CONTROL IS A CREATURE GIVEN A PLAYER'S EIGHT, as the player's double and a Corrupted Stalker have them: a Shred of
 * one type lowers that one, and leaves the seven others and the one resistance alone.
 */
bool FCataclysmShredOnACreatureTest::RunTest(const FString&)
{
	using namespace CataclysmDebuffsOnACreatureTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const FGameplayTag Shred = UCataclysmSkillShapes::StatusTagFor(TEXT("Shred"));
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	ACataclysmEnemyCharacter* Caster = CreatureNumber(World, 0, ECataclysmTeam::Players);
	if (!TestTrue(TEXT("set-up: the Shred tag, the skill table and a caster"),
				  Shred.IsValid() && Table != nullptr && Caster != nullptr))
	{
		return false;
	}

	int32 Stating = 0;
	for (const FName& RowName : Table->GetRowNames())
	{
		FCataclysmWeaponSkill Skill;
		TArray<FString> Named;
		if (UCataclysmWeaponSkills::SkillOfRow(Table, RowName, Skill))
		{
			Skill.Params.Effect.ParseIntoArray(Named, TEXT(","));
		}
		if (!Named.ContainsByPredicate([&Shred](const FString& Each)
				{ return UCataclysmSkillShapes::StatusTagFor(Each.TrimStartAndEnd()) == Shred; }))
		{
			continue;
		}

		++Stating;
		const FString Said = FString::Printf(TEXT("%s, %s"), *RowName.ToString(), *Skill.Name);
		const float Size = Skill.Params.EffectMagnitude > 0.0f
			? Skill.Params.EffectMagnitude
			: UCataclysmSkillEffects::NumbersForEffectTag(Shred).Strength;
		ACataclysmEnemyCharacter* Creature = CreatureNumber(World, Stating);
		if (!TestNotNull(FString::Printf(TEXT("%s: set-up: a creature"), *Said), Creature))
		{
			return false;
		}
		TestEqual(FString::Printf(TEXT("%s: control, before it"), *Said), ResistanceOf(Creature), 40.0f, 0.01f);
		TestTrue(FString::Printf(TEXT("%s: the Shred lands"), *Said),
				 UCataclysmSkillEffects::ApplyNamedEffect(Caster, Creature, Shred, 6.0f, Skill.Params.EffectMagnitude,
														  UCataclysmDamageCalculation::DamageTypeFromTags(Skill.Tags)));
		TestEqual(FString::Printf(TEXT("%s: and takes %.0f off the creature's resistance"), *Said, Size),
				  ResistanceOf(Creature), FMath::Max(0.0f, 40.0f - Size), 0.01f);
	}
	TestTrue(TEXT("rows of the skill table state a Shred. If none, DT_WeaponSkills could not be read"), Stating > 0);

	ACataclysmEnemyCharacter* Double = CreatureNumber(World, Stating + 1);
	if (!TestNotNull(TEXT("set-up: a creature to give the eight"), Double))
	{
		return false;
	}
	UAbilitySystemComponent* Its = Double->GetAbilitySystemComponent();
	Its->AddAttributeSetSubobject(NewObject<UCataclysmResistanceAttributeSet>(Double));
	const FGameplayAttribute Demonic = UCataclysmResistanceAttributeSet::GetDemonicResistanceAttribute();
	const FGameplayAttribute War = UCataclysmResistanceAttributeSet::GetWarResistanceAttribute();
	Its->SetNumericAttributeBase(Demonic, 40.0f);
	Its->SetNumericAttributeBase(War, 40.0f);
	UCataclysmSkillEffects::ApplyNamedEffect(Caster, Double, Shred, 6.0f, 15.0f, FName(TEXT("Demonic")));
	TestEqual(TEXT("control: with a resistance for each type, the one the Shred names falls"),
			  Its->GetNumericAttribute(Demonic), 25.0f, 0.01f);
	TestEqual(TEXT("control: another type's does not"), Its->GetNumericAttribute(War), 40.0f, 0.01f);
	TestEqual(TEXT("control: nor does the one"), ResistanceOf(Double), 40.0f, 0.01f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLongerDebuffOnACreatureTest,
	"Cataclysm.DebuffsOnACreature.DebuffsYouApplyLastLongerReachesEveryDebuffAndItsRefresh",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * With 100% increased `debuff_duration`, each debuff that lowers a figure lasts twice its seconds on a creature, and so do
 * a pin that raises the damage its target takes and a Void Splinter. Four seconds later the same debuff again gives the
 * whole lengthened time back. THE CONTROLS are a caster without the stat, and the same debuff the caster lays on itself.
 */
bool FCataclysmLongerDebuffOnACreatureTest::RunTest(const FString&)
{
	using namespace CataclysmDebuffsOnACreatureTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	ACataclysmEnemyCharacter* Plain = CreatureNumber(World, 0, ECataclysmTeam::Players);
	ACataclysmEnemyCharacter* Lasting = CreatureNumber(World, 1, ECataclysmTeam::Players);
	UCataclysmAbilitySystemComponent* Holder =
		Lasting ? Cast<UCataclysmAbilitySystemComponent>(Lasting->GetAbilitySystemComponent()) : nullptr;
	if (!TestTrue(TEXT("set-up: two casters"), Plain != nullptr && Holder != nullptr))
	{
		return false;
	}
	FCataclysmStatModifier Longer;
	Longer.Bucket = ECataclysmStatBucket::Increased;
	Longer.Source = ECataclysmModifierSource::Enchantment;
	Longer.Value = 100.0f;
	TMap<FName, FCataclysmStatInputs> Inputs;
	Inputs.FindOrAdd(FName(UCataclysmSkillEffects::DebuffDurationStat)).Modifiers = {Longer};
	Holder->SetStatInputs(MoveTemp(Inputs));

	int32 Number = 2;
	const TPair<const TCHAR*, float> Lowering[] = {
		{TEXT("Weaken"), 5.0f}, {TEXT("Shred"), 6.0f}, {TEXT("Withered Touch"), 5.0f},
		{TEXT("Abyssal Aura"), 2.0f}, {TEXT("Battle Cry"), 5.0f},
	};
	for (const TPair<const TCHAR*, float>& Each : Lowering)
	{
		const FGameplayTag Debuff = UCataclysmSkillShapes::StatusTagFor(Each.Key);
		ACataclysmEnemyCharacter* ByPlain = CreatureNumber(World, Number++);
		ACataclysmEnemyCharacter* ByLasting = CreatureNumber(World, Number++);
		if (!TestTrue(FString::Printf(TEXT("%s: set-up"), Each.Key), Debuff.IsValid() && ByPlain && ByLasting))
		{
			return false;
		}
		UCataclysmSkillEffects::ApplyNamedEffect(Plain, ByPlain, Debuff, Each.Value);
		UCataclysmSkillEffects::ApplyNamedEffect(Lasting, ByLasting, Debuff, Each.Value);
		TestEqual(FString::Printf(TEXT("%s: control, its own seconds"), Each.Key), SecondsLeftOn(ByPlain, Debuff), Each.Value,
				  0.01f);
		TestEqual(FString::Printf(TEXT("%s: twice them"), Each.Key), SecondsLeftOn(ByLasting, Debuff), 2.0f * Each.Value,
				  0.01f);
	}

	// THE REFRESH, on a Weaken of five seconds and one of ten.
	const FGameplayTag Weaken = UCataclysmSkillShapes::StatusTagFor(TEXT("Weaken"));
	ACataclysmEnemyCharacter* ByPlain = CreatureNumber(World, Number++);
	ACataclysmEnemyCharacter* ByLasting = CreatureNumber(World, Number++);
	if (!TestTrue(TEXT("set-up: two more creatures"), ByPlain && ByLasting))
	{
		return false;
	}
	for (int32 Time = 0; Time < 2; ++Time)
	{
		UCataclysmSkillEffects::ApplyNamedEffect(Plain, ByPlain, Weaken, 5.0f);
		UCataclysmSkillEffects::ApplyNamedEffect(Lasting, ByLasting, Weaken, 5.0f);
		if (Time == 0)
		{
			World->TimeSeconds += 4.0;
			TestEqual(TEXT("set-up: four seconds later six of the ten are left"), SecondsLeftOn(ByLasting, Weaken), 6.0f, 0.01f);
		}
	}
	TestEqual(TEXT("laid again, it has its ten seconds again"), SecondsLeftOn(ByLasting, Weaken), 10.0f, 0.01f);
	TestEqual(TEXT("control: and five without the stat"), SecondsLeftOn(ByPlain, Weaken), 5.0f, 0.01f);

	// A PIN THAT RAISES THE DAMAGE TAKEN, AND A VOID SPLINTER.
	ACataclysmEnemyCharacter* Pinned = CreatureNumber(World, Number++);
	ACataclysmEnemyCharacter* Splintered = CreatureNumber(World, Number++);
	const FGameplayTag Splinter =
		FGameplayTag::RequestGameplayTag(FName(TEXT("Keyword.DoT.VoidSplinter")), /*ErrorIfNotFound=*/false);
	if (!TestTrue(TEXT("set-up: the last two creatures"), Pinned && Splintered && Splinter.IsValid()))
	{
		return false;
	}
	TestTrue(TEXT("the pin lands"), UCataclysmSkillEffects::ApplyPin(Lasting, Pinned, 2.0f, /*DamageTakenIncrease=*/20.0f));
	TestEqual(TEXT("a pin of two seconds that raises the damage taken lasts four"),
			  SecondsLeftOn(Pinned, UCataclysmSkillEffects::PinnedTag()), 4.0f, 0.01f);
	TestTrue(TEXT("the splinter lands"),
			 UCataclysmSkillEffects::ApplyShareOfHealthOverTime(Lasting, Splintered, 0.01f, 4.0f, Splinter));
	TestEqual(TEXT("a Void Splinter of four seconds lasts eight"), SecondsLeftOn(Splintered, Splinter), 8.0f, 0.01f);

	// ON ITSELF IT IS NO DEBUFF IT APPLIED TO AN ENEMY.
	UCataclysmSkillEffects::ApplyNamedEffect(Lasting, Lasting, Weaken, 5.0f);
	TestEqual(TEXT("control: a Weaken it lays on itself lasts its own five"), SecondsLeftOn(Lasting, Weaken), 5.0f, 0.01f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
