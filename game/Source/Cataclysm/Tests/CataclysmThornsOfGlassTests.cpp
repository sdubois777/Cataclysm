// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAllResistanceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
#include "AbilitySystem/CataclysmCombatEvents.h"
#include "AbilitySystem/CataclysmDebuffs.h"
#include "AbilitySystem/CataclysmDelayedDamage.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmRetaliation.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmSkillShape.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmBonePyreCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyModifiers.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "EngineUtils.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Thorns of Glass: "Strikes back at whatever hits it, at most once per its own attack interval, for a fifth of its own
 * attack damage." A FIFTH since 2026-12-30 and all of it until then; the project owner, 2026-12-26: "Thorns of glass or
 * whatever it's call is still way too strong." Issue #2749 (B2), the owner's ruling of 2026-11-18, which replaced
 * "Reflects 50% of all damage taken back to the attacker": a share of the hit grew with the player's own damage, so the stronger the player, the harder the
 * creature punished them. AT MOST ONCE PER ITS OWN ATTACK INTERVAL since the owner's ruling of 2026-11-19, which
 * replaced "once per hit": a deep floor's armoured Elite carrier struck a new character back for one to four times its
 * health per kill. The mechanism is `UCataclysmRetaliation::StrikeBack`, called by `UCataclysmVitalAttributeSet` under
 * retaliation's own conditions -- a hit that got through, never a tick, and never a blow that cannot be retaliated
 * against -- when `ACataclysmEnemyCharacter::TakeAStrikeBackIfDue` agrees. A test that hits one creature twice moves the
 * world's clock past its interval between the hits, so each hit is struck back as before.
 *
 * THE CHARACTERS ARE REAL: a player pawn with its ability system on a player state, as the game wires one, and creatures
 * of the monsters' side given the row as a spawned creature is, by `ApplyModifierAttributes`. The player is never
 * refreshed, so it holds no class line; its armour, evasion and block chance are set to nought, and it holds no
 * all-resistance set, so a blow on it takes the figure sent. Every creature's four are nought too, so no blow on one is
 * evaded or blocked. Each creature's attack damage is `ThornsCreatureAttackDamage`, written after the row is given.
 *
 * NO ROLL IS LEFT TO CHANCE: `CataclysmTestWorld::MakeWorldThatHasBegunPlay` pins the critical strike roll to 100, which
 * never strikes, and a strike back cannot critically strike anyway. Every reading has a control.
 */
namespace CataclysmThornsOfGlassTest
{
	using Vital = UCataclysmVitalAttributeSet;
	using Combat = UCataclysmCombatAttributeSet;

	constexpr float ThornsMetre = 100.0f;
	constexpr float ThornsCreatureAttackDamage = 200.0f;

	/** A fifth of it, since 2026-12-30, typed: the strike back each test expects. All of it until then. */
	constexpr float ThornsStrikeBackDamage = 40.0f;

	/** The attack damage of a creature whose strike back deals `Damage`. */
	constexpr float ThornsAttackDamageForAStrikeBackOf(float Damage)
	{
		return Damage * ThornsCreatureAttackDamage / ThornsStrikeBackDamage;
	}

	constexpr float ThornsPlayerHealth = 10000.0f;

	float ThornsHealthOf(const AActor* Actor)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		return System ? System->GetNumericAttribute(Vital::GetHealthAttribute()) : -1.0f;
	}

	/**
	 * The attribute's base, ONLY WHERE THE ABILITY SYSTEM HOLDS ITS SET. The player's has no all-resistance set, and
	 * setting an attribute whose set is missing fails an engine `ensure`, which the automation run counts as an error in
	 * whichever test meets it first: window reflect-fixed-hit-w1 failed `ADamageOverTimeTickIsNotStruckBack` on exactly
	 * that, at the first `ThornsUndefended` call on a player. An attribute that is not held is nought already.
	 */
	void ThornsSet(const AActor* Actor, const FGameplayAttribute& Attribute, float Value)
	{
		UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Actor);
		if (System != nullptr && System->HasAttributeSetForAttribute(Attribute))
		{
			System->SetNumericAttributeBase(Attribute, Value);
		}
	}

	/**
	 * No armour, evasion, block chance or all-resistance where the character holds them, so a blow is neither evaded nor
	 * blocked and none of the four reduces it.
	 */
	void ThornsUndefended(const AActor* Actor)
	{
		ThornsSet(Actor, Combat::GetArmorAttribute(), 0.0f);
		ThornsSet(Actor, Combat::GetEvasionAttribute(), 0.0f);
		ThornsSet(Actor, Combat::GetBlockChanceAttribute(), 0.0f);
		ThornsSet(Actor, UCataclysmAllResistanceAttributeSet::GetAllResistanceAttribute(), 0.0f);
	}

	/** The player back to full health, maximum first, with no energy shield to take any of a blow. */
	void ThornsHeal(const AActor* Player)
	{
		ThornsSet(Player, Vital::GetMaxHealthAttribute(), ThornsPlayerHealth);
		ThornsSet(Player, Vital::GetHealthAttribute(), ThornsPlayerHealth);
		ThornsSet(Player, Vital::GetEnergyShieldAttribute(), 0.0f);
	}

	/**
	 * "25%-50% of damage taken is dealt over 4-8 seconds", its two stats written on a stat line as a gear refresh writes
	 * them. It replaces the whole stat line, as `SetStatInputs` does; a player here holds none.
	 */
	void ThornsWearDelayedDamage(UCataclysmAbilitySystemComponent* Wearer, float SharePercent, float Seconds)
	{
		TMap<FName, FCataclysmStatInputs> Inputs;
		const auto Add = [&Inputs](const TCHAR* Stat, float Value)
		{
			FCataclysmStatModifier Flat;
			Flat.Bucket = ECataclysmStatBucket::Flat;
			Flat.Source = ECataclysmModifierSource::Enchantment;
			Flat.Value = Value;
			FCataclysmStatInputs& Line = Inputs.FindOrAdd(FName(Stat));
			Line.Base = 0.0f;
			Line.Modifiers = {Flat};
		};
		Add(UCataclysmDelayedDamage::SharePercentStat, SharePercent);
		Add(UCataclysmDelayedDamage::SecondsStat, Seconds);
		Wearer->SetStatInputs(MoveTemp(Inputs));
	}

	/** A player pawn with its ability system on a player state, undefended, with an attack damage of 100. */
	ACataclysmPlayerCharacter* SpawnThornsPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Player =
			World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (State == nullptr || Player == nullptr)
		{
			return nullptr;
		}
		Player->SetPlayerState(State);
		Player->OnRep_PlayerState();
		ThornsHeal(Player);
		ThornsUndefended(Player);
		ThornsSet(Player, Combat::GetAttackDamageAttribute(), 100.0f);
		ThornsSet(Player, Vital::GetMaxManaAttribute(), 1000.0f);
		ThornsSet(Player, Vital::GetManaAttribute(), 1000.0f);
		return Player;
	}

	/** Thorns of Glass, given as a spawned creature is given its rows, and its attack damage written again after. */
	void GiveThorns(ACataclysmEnemyCharacter* Creature)
	{
		Creature->ModifierRows.AddUnique(FName(UCataclysmEnemyModifiers::ThornsOfGlassRow));
		Creature->ApplyModifierAttributes();
		ThornsSet(Creature, Combat::GetAttackDamageAttribute(), ThornsCreatureAttackDamage);
	}

	/** A creature of the monsters' side with this much health, undefended, and Thorns of Glass when asked. */
	ACataclysmEnemyCharacter* SpawnThornsCreature(UWorld* World, const FVector& Where, bool bThorns,
												  float Health = 100000.0f)
	{
		ACataclysmEnemyCharacter* Creature = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator);
		if (Creature == nullptr)
		{
			return nullptr;
		}
		Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Monsters));
		Creature->SetHealth(Health);
		Creature->SetArmour(0.0f);
		ThornsUndefended(Creature);
		ThornsSet(Creature, Combat::GetAttackDamageAttribute(), ThornsCreatureAttackDamage);
		if (bThorns)
		{
			GiveThorns(Creature);
		}
		return Creature;
	}

	/** The player's plain hit at 100% of its attack damage, as a skill's blow is dealt. @return the figure sent. */
	float ThornsPlayerHits(ACataclysmPlayerCharacter* Player, ACataclysmEnemyCharacter* Creature,
						   const FCataclysmHitDelivery& Delivery = FCataclysmHitDelivery())
	{
		return UCataclysmSkillEffects::ApplyHit(Player, Creature, /*DamagePercent=*/100.0f, FGameplayTagContainer(),
												Delivery);
	}

	/** A Brute's designed attack interval, `ACataclysmBruteCharacter::DesignedAttackIntervalSeconds`: issue #2854's Boss. */
	constexpr float ThornsBruteIntervalSeconds = 1.2f;

	/** How many pulses of an aura `ThornsHitAtAnAurasCadence` lands, and how far apart: the spacing of issue #2854's log. */
	constexpr int32 ThornsAuraPulses = 7;
	constexpr double ThornsAuraPulseSpacingSeconds = 1.001;

	/** What `ThornsHitAtAnAurasCadence` saw. */
	struct FThornsCadenceReading
	{
		/** Which of the pulses, counted from nought, drew a strike back. */
		TArray<int32> PulsesStruckBack;
		/** How many of the quick hits and burn ticks between the pulses drew one. */
		int32 OthersStruckBack = 0;
		/** Every blow dealt, and how many of them landed on the creature. */
		int32 Blows = 0;
		int32 Landed = 0;
		/** What the player lost altogether. */
		float PlayerLost = 0.0f;
	};

	/**
	 * SINCE 2026-12-16 THE "PULSE" HERE IS AN AREA HIT WITH NO SKILL ON IT, AND NOT AN AURA'S. The owner ruled that day
	 * that an aura's pulse does not set Thorns of Glass off (`Cataclysm.AnswersHitsOnly.` holds that with the real
	 * Conflagration), so what these readings measure is the cadence of an area hit every second against the creature's
	 * own attack interval: the spacing of issue #2854's log, whatever dealt it. A skill's repeated area blow, such as
	 * Pyroclasm's spin, is such a hit. The names below still say pulse, for the log they reproduce.
	 *
	 * ISSUE #2854'S CADENCE, ON THE WORLD CLOCK: the player's aura hits the creature once a second, 1.001 seconds apart
	 * as the owner's log has Conflagration's pulses; a twentieth and a tenth of a second after each pulse a quick hit
	 * lands, as Compel's and a basic attack's did inside the same second; and half-way between, a burn tick. Each blow
	 * is dealt at its own moment, and whether the player lost health to it is read straight after it.
	 *
	 * THE QUICK HITS COME NO LATER THAN 0.1 SECONDS AFTER A PULSE ON PURPOSE: the latest, after a pulse that was not
	 * struck back, is 1.101 seconds after the last strike back, inside a Brute's 1.2. One at 0.2 would be at 1.201 and
	 * due, which is the rule working and not what these readings are about.
	 */
	FThornsCadenceReading ThornsHitAtAnAurasCadence(UWorld* World, ACataclysmPlayerCharacter* Player,
													ACataclysmEnemyCharacter* Creature)
	{
		FCataclysmHitDelivery Pulse;
		Pulse.bIsArea = true;
		Pulse.bCarriesNoAilmentChance = true;
		FCataclysmHitDelivery Quick;
		Quick.bCarriesNoAilmentChance = true;
		FCataclysmHitDelivery Tick;
		Tick.bIsDamageOverTime = true;
		Tick.bCarriesNoAilmentChance = true;

		FThornsCadenceReading Reading;
		const double Start = World->TimeSeconds;
		const float PlayerAtStart = ThornsHealthOf(Player);
		const auto StruckBackFor = [World, Player, Creature, Start, &Reading](double At,
																			  const FCataclysmHitDelivery& Delivery)
		{
			World->TimeSeconds = Start + At;
			const float PlayerBefore = ThornsHealthOf(Player);
			const float CreatureBefore = ThornsHealthOf(Creature);
			ThornsPlayerHits(Player, Creature, Delivery);
			++Reading.Blows;
			Reading.Landed += ThornsHealthOf(Creature) < CreatureBefore ? 1 : 0;
			return ThornsHealthOf(Player) < PlayerBefore - 0.01f;
		};
		for (int32 Index = 0; Index < ThornsAuraPulses; ++Index)
		{
			const double At = static_cast<double>(Index) * ThornsAuraPulseSpacingSeconds;
			if (StruckBackFor(At, Pulse))
			{
				Reading.PulsesStruckBack.Add(Index);
			}
			Reading.OthersStruckBack += StruckBackFor(At + 0.05, Quick) ? 1 : 0;
			Reading.OthersStruckBack += StruckBackFor(At + 0.1, Quick) ? 1 : 0;
			Reading.OthersStruckBack += StruckBackFor(At + 0.5, Tick) ? 1 : 0;
		}
		Reading.PlayerLost = PlayerAtStart - ThornsHealthOf(Player);
		return Reading;
	}

	/** The pulses a reading drew strike backs from, for a message: "0, 2, 4, 6". */
	FString ThornsPulsesSaid(const FThornsCadenceReading& Reading)
	{
		TArray<FString> Said;
		for (const int32 Index : Reading.PulsesStruckBack)
		{
			Said.Add(FString::FromInt(Index));
		}
		return FString::Join(Said, TEXT(", "));
	}

	/** One generated row by its weapon type, damage type and designed slot, or an empty one. */
	FCataclysmWeaponSkill ThornsRow(const TCHAR* WeaponType, const TCHAR* DamageType, ECataclysmAbilitySlot In)
	{
		for (const FCataclysmWeaponSkill& Skill :
			 UCataclysmWeaponSkills::SkillsFor(UCataclysmWeaponSkills::LoadGeneratedTable(), WeaponType, DamageType))
		{
			if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) == In)
			{
				return Skill;
			}
		}
		return FCataclysmWeaponSkill();
	}

	/**
	 * A generated row granted to the player in its designed slot at level 100 and stamped as a weapon's grant stamps it,
	 * as `CataclysmAuraDamageTests.cpp` grants one. Switched on when asked. Null when anything is missing or refused.
	 */
	template <typename TSkill>
	TSkill* ThornsGranted(ACataclysmPlayerCharacter* Player, const FCataclysmWeaponSkill& Row, bool bSwitchOn)
	{
		UCataclysmAbilitySystemComponent* System =
			Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
		if (System == nullptr || Row.Name.IsEmpty())
		{
			return nullptr;
		}
		const FGameplayAbilitySpecHandle Handle = System->GiveAbilityInSlot(
			TSkill::StaticClass(), UCataclysmWeaponSkills::DesignedSlotOf(Row), /*Level=*/100, Player);
		FGameplayAbilitySpec* Spec = Handle.IsValid() ? System->FindAbilitySpecFromHandle(Handle) : nullptr;
		TSkill* Skill = Spec ? Cast<TSkill>(Spec->GetPrimaryInstance()) : nullptr;
		if (Skill == nullptr)
		{
			return nullptr;
		}
		UCataclysmWeaponSkills::StampOnto(*Skill, Row);
		if (bSwitchOn && !System->TryActivateAbility(Handle, /*bAllowRemoteActivation=*/false))
		{
			return nullptr;
		}
		return Skill;
	}

	/** Conflagration, the Demonic aura row, granted to the player and switched on: 10% of weapon damage within 4 m. */
	UCataclysmAuraSkill* ThornsConflagration(ACataclysmPlayerCharacter* Player)
	{
		const FCataclysmWeaponSkill Row = ThornsRow(TEXT("Fist"), TEXT("Demonic"), ECataclysmAbilitySlot::Aura);
		return Row.Name == TEXT("Conflagration") && Row.DamagePercent > 0.0f
			? ThornsGranted<UCataclysmAuraSkill>(Player, Row, /*bSwitchOn=*/true)
			: nullptr;
	}

	/** Whether the player carries Beguiling's charm. */
	bool ThornsCharmed(const ACataclysmPlayerCharacter* Player)
	{
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Player);
		const FGameplayTag Charm = UCataclysmSkillShapes::StatusTagFor(TEXT("Beguiling"));
		return System != nullptr && Charm.IsValid() && System->HasMatchingGameplayTag(Charm);
	}

	/** The bone pyres standing in the world, unspent and unbroken. */
	int32 ThornsPyresStanding(UWorld* World)
	{
		int32 Standing = 0;
		for (TActorIterator<ACataclysmBonePyreCharacter> It(World); It; ++It)
		{
			Standing += IsValid(*It) && !It->bPyreSpent && !UCataclysmSkillEffects::IsDead(*It) ? 1 : 0;
		}
		return Standing;
	}
}

#define CATACLYSM_THORNS_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

/**
 * THE CONTROL FIRST: a creature without the row sends nothing back. Then the player hits a creature carrying it, and
 * loses a fifth of the creature's own attack damage, being undefended.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassStrikesBackTest,
	"Cataclysm.ThornsOfGlass.AHitIsStruckBackForAFifthOfTheCreaturesOwnAttackDamage")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Plain = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), false);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(0.0f, 3.0f * ThornsMetre, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a plain creature"), Plain)
		|| !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}

	float Before = ThornsHealthOf(Player);
	const float SentToPlain = ThornsPlayerHits(Player, Plain);
	if (!TestTrue(FString::Printf(TEXT("control: the player's hit was sent (%.2f)"), SentToPlain), SentToPlain > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: a creature without the row strikes back nothing"), ThornsHealthOf(Player), Before, 0.001f);

	Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	TestEqual(FString::Printf(TEXT("a creature carrying the row strikes back for a fifth of its own attack damage, %.0f"),
							  ThornsStrikeBackDamage),
			  Before - ThornsHealthOf(Player), ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * "FOR A FIFTH OF ITS OWN ATTACK DAMAGE", NOT A SHARE OF THE HIT: a hit of ten and a hit of a thousand are struck
 * back for the same figure. Until issue #2749 the second sent back fifty times what the first did.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassAnyHitTest,
	"Cataclysm.ThornsOfGlass.AHitOfTenAndAHitOfAThousandAreStruckBackForTheSame")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}

	ThornsSet(Player, Combat::GetAttackDamageAttribute(), 10.0f);
	float Before = ThornsHealthOf(Player);
	const float SentSmall = ThornsPlayerHits(Player, Thorned);
	const float BackForSmall = Before - ThornsHealthOf(Player);

	ThornsHeal(Player);
	ThornsSet(Player, Combat::GetAttackDamageAttribute(), 1000.0f);
	// PAST ITS ATTACK INTERVAL, so the second hit is due a strike back as the first was. Issue #2749, the owner's
	// ruling of 2026-11-19: at most once per its own attack interval.
	World->TimeSeconds += Thorned->SecondsBetweenAttacks() + 0.01f;
	Before = ThornsHealthOf(Player);
	const float SentLarge = ThornsPlayerHits(Player, Thorned);
	const float BackForLarge = Before - ThornsHealthOf(Player);

	if (!TestTrue(FString::Printf(TEXT("set-up: the second hit was sent at about a hundred times the first: %.2f and %.2f"),
								  SentSmall, SentLarge),
				  SentSmall > 0.0f && SentLarge >= SentSmall * 50.0f))
	{
		return false;
	}
	TestEqual(TEXT("the small hit is struck back for a fifth of the creature's attack damage"), BackForSmall,
			  ThornsStrikeBackDamage, 0.01f);
	TestEqual(TEXT("and the large one for the same"), BackForLarge, BackForSmall, 0.01f);
	return true;
}

/**
 * "ONCE PER HIT": a damage over time tick is not a hit, and is not struck back. The design's Retaliation section says
 * retaliation "answers a hit, not a tick", and the strike back is made under retaliation's own conditions. THE CONTROL
 * AFTER: an ordinary blow on the same creature is struck back, so the first reading is about ticks.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassNoTickTest,
	"Cataclysm.ThornsOfGlass.ADamageOverTimeTickIsNotStruckBack")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}

	FCataclysmHitDelivery OverTime;
	OverTime.bIsDamageOverTime = true;
	const float CreatureBefore = ThornsHealthOf(Thorned);
	float Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned, OverTime);
	if (!TestTrue(FString::Printf(TEXT("set-up: the tick landed on the creature (%.2f)"),
								  CreatureBefore - ThornsHealthOf(Thorned)),
				  ThornsHealthOf(Thorned) < CreatureBefore))
	{
		return false;
	}
	TestEqual(TEXT("a damage over time tick is not struck back"), ThornsHealthOf(Player), Before, 0.001f);

	Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	TestEqual(TEXT("control: while an ordinary blow on the same creature is"), Before - ThornsHealthOf(Player),
			  ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * ONE AREA BLOW ON THREE THORNED CREATURES IS THREE HITS, AND IS STRUCK BACK THREE TIMES, one for each creature it
 * struck. The blow is a point-blank nova of 4 m, started by `UCataclysmTriggeredSkill::Trigger` -- the call Echo
 * Chamber makes for its copy, so a copy's blows are struck back as the player's own are. It is given the player's own
 * place, as `Cataclysm.AoeStrikesAllies.` gives its nova, only because a test world is never ticked: a start without
 * one waits for an attack clip that never plays.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassAreaBlowTest,
	"Cataclysm.ThornsOfGlass.ATriggeredAreaBlowOnThreeThornedCreaturesIsStruckBackThreeTimes")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	if (!TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	const FVector Here = Player->GetActorLocation();
	const TArray<FVector> Places = {Here + FVector(2.0f * ThornsMetre, 0.0f, 0.0f),
									Here + FVector(-2.0f * ThornsMetre, 0.0f, 0.0f),
									Here + FVector(0.0f, 2.0f * ThornsMetre, 0.0f)};
	TArray<ACataclysmEnemyCharacter*> Thorned;
	TArray<float> CreaturesBefore;
	for (const FVector& Place : Places)
	{
		ACataclysmEnemyCharacter* Creature = SpawnThornsCreature(World, Place, true);
		if (!TestNotNull(TEXT("set-up: a thorned creature"), Creature))
		{
			return false;
		}
		Thorned.Add(Creature);
		CreaturesBefore.Add(ThornsHealthOf(Creature));
	}

	FCataclysmWeaponSkill Nova;
	Nova.Slot = ECataclysmAbilitySlot::Heavy;
	Nova.Name = TEXT("A point-blank nova");
	Nova.Shape = ECataclysmSkillShape::Strike;
	Nova.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=4; Angle=360"));
	Nova.Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.AOE.PointBlank, Type.Melee"));
	const FVector Aim = Here + FVector(1.0f * ThornsMetre, 0.0f, 0.0f);

	const float Before = ThornsHealthOf(Player);
	if (!TestTrue(TEXT("set-up: the nova starts from the player's own place"),
				  UCataclysmTriggeredSkill::Trigger(Player, Nova, Aim, /*DamageShare=*/1.0f, /*bPaysCost=*/false, &Here)))
	{
		return false;
	}
	for (int32 Index = 0; Index < Thorned.Num(); ++Index)
	{
		if (!TestTrue(FString::Printf(TEXT("set-up: the one blow struck creature %d (%.2f)"), Index,
									  CreaturesBefore[Index] - ThornsHealthOf(Thorned[Index])),
					  ThornsHealthOf(Thorned[Index]) < CreaturesBefore[Index]))
		{
			return false;
		}
	}
	TestEqual(TEXT("three thorned creatures struck by one blow strike back three times"), Before - ThornsHealthOf(Player),
			  3.0f * ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * THE STRIKE BACK IS A RETURNED BLOW: announced with the retaliation mark, which the player's hit log reads as
 * "reflected or retaliation", and carrying the no-retaliation mark, so a player with retaliation does not answer it.
 * FOUR READINGS:
 * 1. THE CONTROL: the player, with no retaliation, hits the creature and is struck back.
 * 2. THE SECOND CONTROL: the creature's own plain blow on the player, now holding 20 retaliation, is announced unmarked
 *    and is answered.
 * 3. The player, holding 20 retaliation, hits the creature as in 1, and is struck back: the creature loses what it lost
 *    in 1, so the strike back was not answered.
 * 4. `UCataclysmRetaliation::StrikeBack` called on its own, at the player still holding 20 retaliation: the player is
 *    struck, and the creature's health does not move. This reading decides the question by itself.
 * COMPARED WITH READING 1 AND NOT WITH THE FIGURE SENT, AND EVERY HIT OF THE PLAYER'S CARRIES NO AILMENT CHANCE. Window
 * reflect-fixed-hit-w1 compared the creature's loss with the figure `ApplyHit` sent and read 110 against 100, with
 * nothing in the log to say where the 10 came from; the figure sent is taken before the creature's own damage step.
 * The figures are printed (THORNS STRIKE BACK UNANSWERED), so a run says what each reading cost.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassReturnedBlowTest,
	"Cataclysm.ThornsOfGlass.AStrikeBackIsMarkedReturnedAndARetaliatingPlayerDoesNotAnswerIt")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	UCataclysmCombatEvents* Events = UCataclysmCombatEvents::In(World);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned)
		|| !TestNotNull(TEXT("set-up: the announcer"), Events))
	{
		return false;
	}

	// EVERY ANNOUNCED BLOW ON THE PLAYER, with whether it carried the retaliation mark.
	TArray<bool> Marks;
	const FDelegateHandle Listening = Events->OnHit.AddLambda([&Marks, Player](const FCataclysmHitNotice& Notice)
	{
		if (Notice.Target == Player && Notice.Landed > 0.0f)
		{
			Marks.Add(Notice.bRetaliation);
		}
	});
	ON_SCOPE_EXIT { Events->OnHit.Remove(Listening); };

	FCataclysmHitDelivery NoAilment;
	NoAilment.bCarriesNoAilmentChance = true;

	// 1. THE CONTROL: no retaliation, the player hits, and is struck back.
	float PlayerBefore = ThornsHealthOf(Player);
	float CreatureBefore = ThornsHealthOf(Thorned);
	const float SentWithNone = ThornsPlayerHits(Player, Thorned, NoAilment);
	const float LostWithNone = CreatureBefore - ThornsHealthOf(Thorned);
	const float StruckBackWithNone = PlayerBefore - ThornsHealthOf(Player);
	if (!TestTrue(FString::Printf(TEXT("control: with no retaliation the creature loses %.2f and strikes back for %.2f"),
								  LostWithNone, StruckBackWithNone),
				  LostWithNone > 0.0f && StruckBackWithNone > 0.0f))
	{
		return false;
	}

	// 2. THE SECOND CONTROL: holding 20 retaliation, the player answers the creature's own plain blow.
	ThornsHeal(Player);
	ThornsSet(Player, Combat::GetRetaliationAttribute(), 20.0f);
	CreatureBefore = ThornsHealthOf(Thorned);
	UCataclysmSkillEffects::ApplyHit(Thorned, Player, /*DamagePercent=*/100.0f, FGameplayTagContainer(),
									 FCataclysmHitDelivery());
	const float Answered = CreatureBefore - ThornsHealthOf(Thorned);
	if (!TestTrue(FString::Printf(TEXT("control: the player's retaliation answers the creature's plain blow (%.2f)"),
								  Answered),
				  Answered > 0.0f))
	{
		return false;
	}

	// 3. HOLDING 20 RETALIATION, the player hits as in 1, and is struck back. PAST THE CREATURE'S ATTACK INTERVAL since
	// reading 1's strike back, so this hit is due one: at most once per its own attack interval (the owner, 2026-11-19).
	World->TimeSeconds += Thorned->SecondsBetweenAttacks() + 0.01f;
	ThornsHeal(Player);
	PlayerBefore = ThornsHealthOf(Player);
	CreatureBefore = ThornsHealthOf(Thorned);
	const float SentWithTwenty = ThornsPlayerHits(Player, Thorned, NoAilment);
	const float LostWithTwenty = CreatureBefore - ThornsHealthOf(Thorned);
	const float StruckBackWithTwenty = PlayerBefore - ThornsHealthOf(Player);

	// 4. THE STRIKE BACK ON ITS OWN, at the player still holding 20 retaliation, with no hit of the player's around it:
	// the player loses a fifth of the creature's attack damage, and the creature's health does not move, because nothing
	// answers the strike back. Reading 3 compares two hits; this one isolates the strike back, so the two cannot be confused.
	ThornsHeal(Player);
	PlayerBefore = ThornsHealthOf(Player);
	CreatureBefore = ThornsHealthOf(Thorned);
	const float StruckBackAlone = UCataclysmRetaliation::StrikeBack(Thorned, Player);
	const float PlayerLostAlone = PlayerBefore - ThornsHealthOf(Player);
	const float CreatureMovedAlone = CreatureBefore - ThornsHealthOf(Thorned);

	AddInfo(FString::Printf(TEXT("THORNS STRIKE BACK UNANSWERED: sent %.2f, then %.2f; the creature lost %.2f with no "
								 "retaliation and %.2f with 20; struck back for %.2f, then %.2f; a plain blow was "
								 "answered for %.2f; the strike back alone took %.2f (returned %.2f) and moved the "
								 "creature's health by %.2f"),
							SentWithNone, SentWithTwenty, LostWithNone, LostWithTwenty, StruckBackWithNone,
							StruckBackWithTwenty, Answered, PlayerLostAlone, StruckBackAlone, CreatureMovedAlone));
	TestEqual(TEXT("holding 20 retaliation the creature loses what it lost holding none: the strike back is not answered"),
			  LostWithTwenty, LostWithNone, 0.01f);
	TestTrue(FString::Printf(TEXT("set-up: the strike back on its own lands on the player (%.2f)"), PlayerLostAlone),
			 PlayerLostAlone > 0.0f);
	TestEqual(TEXT("the strike back on its own leaves the creature's health where it was: nothing answers it"),
			  CreatureMovedAlone, 0.0f, 0.01f);

	if (TestEqual(TEXT("set-up: four blows on the player were announced"), Marks.Num(), 4))
	{
		TestTrue(TEXT("the first strike back carries the retaliation mark"), Marks[0]);
		TestFalse(TEXT("control: the creature's plain blow carries none"), Marks[1]);
		TestTrue(TEXT("the second strike back carries it"), Marks[2]);
		TestTrue(TEXT("and the strike back on its own carries it"), Marks[3]);
	}
	return true;
}

/**
 * A HIT THAT KILLS THE CREATURE IS STILL STRUCK BACK. A labelled judgement of issue #2749 (B2), not ruled in words: the
 * attribute set makes the strike back before it writes the creature's health, which is where a death is handled, as
 * retaliation has always been paid. A thorned creature of ten health, a hit of a hundred.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassKillingHitTest,
	"Cataclysm.ThornsOfGlass.AHitThatKillsTheCreatureIsStillStruckBack")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned =
		SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true, /*Health=*/10.0f);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}

	const float Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	if (!TestTrue(TEXT("set-up: the hit killed the creature"), UCataclysmSkillEffects::IsDead(Thorned)))
	{
		return false;
	}
	TestEqual(TEXT("and it struck back as it fell, for a fifth of its attack damage"), Before - ThornsHealthOf(Player),
			  ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * AT MOST ONCE PER ITS OWN ATTACK INTERVAL: three hits at one moment are struck back once. The project owner,
 * 2026-11-19: "It can strike back at most once per its own attack interval, so it returns about what its own swings
 * would deal". THE CONTROL: each of the three hits landed on the creature, so the two that drew nothing were hits that
 * got through and not hits that missed.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassOncePerIntervalTest,
	"Cataclysm.ThornsOfGlass.HitsWithinItsAttackIntervalAreStruckBackOnce")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}

	const float PlayerBefore = ThornsHealthOf(Player);
	int32 Landed = 0;
	for (int32 Hit = 0; Hit < 3; ++Hit)
	{
		const float CreatureBefore = ThornsHealthOf(Thorned);
		ThornsPlayerHits(Player, Thorned);
		Landed += ThornsHealthOf(Thorned) < CreatureBefore ? 1 : 0;
	}
	if (!TestEqual(TEXT("CONTROL: all three hits landed on the creature"), Landed, 3))
	{
		return false;
	}
	TestEqual(TEXT("three hits at one moment are struck back once, for a fifth of its attack damage"),
			  PlayerBefore - ThornsHealthOf(Player), ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * ITS OWN ATTACK INTERVAL, AND THEN AGAIN: a hit is struck back; a hit a tenth of a second before its interval has
 * passed is not; a hit just after it is. The interval is the one its own swings use, `SecondsBetweenAttacks`, 1.5
 * seconds for a creature that states none.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassAgainAfterIntervalTest,
	"Cataclysm.ThornsOfGlass.AHitAfterItsAttackIntervalIsStruckBackAgain")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	const float Interval = Thorned->SecondsBetweenAttacks();
	TestEqual(TEXT("set-up: a creature that states no interval swings every 1.5 seconds"), Interval, 1.5f, 0.001f);

	float Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	TestEqual(TEXT("the first hit is struck back"), Before - ThornsHealthOf(Player), ThornsStrikeBackDamage, 0.01f);

	World->TimeSeconds += Interval - 0.1f;
	Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	TestEqual(TEXT("a hit a tenth of a second before its interval has passed is not"), Before - ThornsHealthOf(Player),
			  0.0f, 0.01f);

	World->TimeSeconds += 0.2f;
	Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	TestEqual(TEXT("a hit just after it is struck back again"), Before - ThornsHealthOf(Player),
			  ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * EACH CARRIER KEEPS ITS OWN CLOCK: one area blow on two thorned creatures is struck back once by each; the same blow
 * again at once draws nothing from either; past their interval it draws one from each again. The blow is the point-blank
 * nova `ATriggeredAreaBlowOnThreeThornedCreaturesIsStruckBackThreeTimes` uses.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassEachItsOwnClockTest,
	"Cataclysm.ThornsOfGlass.AnAreaHitOnTwoCarriersIsStruckBackOnceByEachAndNotAgainWithinTheirIntervals")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	if (!TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	const FVector Here = Player->GetActorLocation();
	ACataclysmEnemyCharacter* First = SpawnThornsCreature(World, Here + FVector(2.0f * ThornsMetre, 0.0f, 0.0f), true);
	ACataclysmEnemyCharacter* Second = SpawnThornsCreature(World, Here + FVector(-2.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a first carrier"), First) || !TestNotNull(TEXT("set-up: a second carrier"), Second))
	{
		return false;
	}

	FCataclysmWeaponSkill Nova;
	Nova.Slot = ECataclysmAbilitySlot::Heavy;
	Nova.Name = TEXT("A point-blank nova");
	Nova.Shape = ECataclysmSkillShape::Strike;
	Nova.Params = UCataclysmSkillShapes::ParseParams(TEXT("Radius=4; Angle=360"));
	Nova.Tags = UCataclysmSkillShapes::TagsFromCell(TEXT("Type.AOE.PointBlank, Type.Melee"));
	const FVector Aim = Here + FVector(1.0f * ThornsMetre, 0.0f, 0.0f);
	const auto NovaCost = [&]() -> float
	{
		const float Before = ThornsHealthOf(Player);
		const float FirstBefore = ThornsHealthOf(First);
		const float SecondBefore = ThornsHealthOf(Second);
		const bool bStarted = UCataclysmTriggeredSkill::Trigger(Player, Nova, Aim, /*DamageShare=*/1.0f,
																/*bPaysCost=*/false, &Here);
		const bool bStruckBoth = ThornsHealthOf(First) < FirstBefore && ThornsHealthOf(Second) < SecondBefore;
		return bStarted && bStruckBoth ? Before - ThornsHealthOf(Player) : -1.0f;
	};

	TestEqual(TEXT("one area blow on two carriers is struck back once by each"), NovaCost(),
			  2.0f * ThornsStrikeBackDamage, 0.01f);
	TestEqual(TEXT("the same blow again at once draws nothing from either"), NovaCost(), 0.0f, 0.01f);
	World->TimeSeconds += First->SecondsBetweenAttacks() + 0.01f;
	TestEqual(TEXT("past their interval it draws one from each again"), NovaCost(), 2.0f * ThornsStrikeBackDamage,
			  0.01f);
	return true;
}

/**
 * AN AREA HIT EVERY SECOND, NOT AN AURA'S PULSE, since 2026-12-16: see `ThornsHitAtAnAurasCadence`. This test was
 * `AnAuraHittingEverySecondWithTicksBetweenIsStruckBackOncePerABrutesInterval` until then.
 *
 * ISSUE #2854, BEFORE ITS CARRIER WAS HASTED: an aura hitting a carrier of a Brute's 1.2 second interval once every
 * 1.001 seconds, with two quick hits after each pulse and a burn tick between, for seven pulses. A pulse is struck back
 * only once 1.2 seconds have passed since the last strike back, so pulses 0, 2, 4 and 6 are and 1, 3 and 5 are not;
 * the quick hits fall inside the interval and the ticks are never struck back. THE TICKS ARE TESTED HERE AND NOT IN THE
 * HASTED TEST BELOW: the tick 1.501 seconds after a strike back is past this interval, so a tick that was struck back
 * would be, and would refuse the pulse at 2.002. THE CONTROL: every blow landed on the creature, so a blow that drew
 * nothing got through and was refused, not missed.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassAuraCadenceTest,
	"Cataclysm.ThornsOfGlass.AnAreaHitEverySecondWithTicksBetweenIsStruckBackOncePerABrutesInterval")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	Thorned->AttackIntervalSeconds = ThornsBruteIntervalSeconds;
	if (!TestEqual(TEXT("set-up: the carrier swings every 1.2 seconds, a Brute's interval"),
				   Thorned->SecondsBetweenAttacks(), ThornsBruteIntervalSeconds, 0.001f))
	{
		return false;
	}

	const FThornsCadenceReading Reading = ThornsHitAtAnAurasCadence(World, Player, Thorned);
	AddInfo(FString::Printf(TEXT("THORNS AT AN AURA'S CADENCE, 1.2 s: %d blows, %d landed; pulses struck back: %s; "
								 "others struck back: %d; the player lost %.2f"),
							Reading.Blows, Reading.Landed, *ThornsPulsesSaid(Reading), Reading.OthersStruckBack,
							Reading.PlayerLost));
	if (!TestEqual(TEXT("CONTROL: every pulse, quick hit and tick landed on the creature"), Reading.Landed,
				   Reading.Blows))
	{
		return false;
	}
	TestEqual(TEXT("pulses 0, 2, 4 and 6 are struck back, 1.2 seconds or more after the last strike back"),
			  ThornsPulsesSaid(Reading), FString(TEXT("0, 2, 4, 6")));
	TestEqual(TEXT("no quick hit and no tick draws a strike back"), Reading.OthersStruckBack, 0);
	TestEqual(TEXT("so the player lost four of the creature's strike backs in six seconds"), Reading.PlayerLost,
			  4.0f * ThornsStrikeBackDamage, 0.05f);
	return true;
}

/**
 * ISSUE #2854'S DEATH: THE SAME CADENCE, ON A CARRIER HASTED AS INFERNAL SACRIFICE HASTES ITSELF. The Boss Brute
 * sacrificed an ally half a second before the four strike backs that killed the owner, and Infernal Sacrifice grants
 * its carrier Commander, a fifth more attack speed, for `UCataclysmEnemyModifiers::SacrificeBuffSeconds`. Its interval
 * is then 1.2 / 1.2 = 1 second, which is "its own attack interval" as the row and the owner's ruling of 2026-11-19 read
 * it, so a pulse 1.001 seconds after the last strike back is due one: all seven are struck back. The quick hits a
 * twentieth and a tenth after each pulse draw none, nor do the ticks, which come half a second after a strike back and
 * so could not be due here even if they were asked; the test above is the one that holds ticks to the rule.
 *
 * AN AREA HIT EVERY SECOND, NOT AN AURA'S PULSE, since 2026-12-16: see `ThornsHitAtAnAurasCadence`. This test was
 * `ACarrierHastedByItsOwnSacrificeStrikesBackAtEachPulseOfAnAuraEverySecond` until then.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassHastedCadenceTest,
	"Cataclysm.ThornsOfGlass.ACarrierHastedByItsOwnSacrificeStrikesBackAtEachAreaHitEverySecond")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	Thorned->AttackIntervalSeconds = ThornsBruteIntervalSeconds;

	// HASTED THE WAY INFERNAL SACRIFICE HASTES ITS CARRIER: Commander, granted by the creature to itself.
	const FGameplayTag Haste = UCataclysmSkillShapes::StatusTagFor(TEXT("Commander"));
	if (!TestTrue(TEXT("set-up: Commander is in the tag vocabulary"), Haste.IsValid())
		|| !TestTrue(TEXT("set-up: the carrier hastes itself as Infernal Sacrifice does"),
					 UCataclysmSkillEffects::ApplyTagForDuration(Thorned, Thorned, Haste,
																 UCataclysmEnemyModifiers::SacrificeBuffSeconds)))
	{
		return false;
	}
	if (!TestEqual(TEXT("set-up: hasted by a fifth, the carrier swings every second"), Thorned->SecondsBetweenAttacks(),
				   1.0f, 0.001f))
	{
		return false;
	}
	// ITS ATTACK DAMAGE WRITTEN AGAIN AFTER THE HASTE, as `GiveThorns` writes it after the row, so the figure each
	// strike back is measured against is this test's own whatever granting a tag may refresh. Commander names speeds
	// alone ("All nearby allies gain 20% increased movement speed and attack speed").
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsCreatureAttackDamage);

	const FThornsCadenceReading Reading = ThornsHitAtAnAurasCadence(World, Player, Thorned);
	AddInfo(FString::Printf(TEXT("THORNS AT AN AURA'S CADENCE, HASTED to %.3f s: %d blows, %d landed; pulses struck "
								 "back: %s; others struck back: %d; the player lost %.2f"),
							Thorned->SecondsBetweenAttacks(), Reading.Blows, Reading.Landed, *ThornsPulsesSaid(Reading),
							Reading.OthersStruckBack, Reading.PlayerLost));
	if (!TestEqual(TEXT("CONTROL: every pulse, quick hit and tick landed on the creature"), Reading.Landed,
				   Reading.Blows))
	{
		return false;
	}
	TestEqual(TEXT("every pulse is struck back, each 1.001 seconds after the last strike back"),
			  ThornsPulsesSaid(Reading), FString(TEXT("0, 1, 2, 3, 4, 5, 6")));
	TestEqual(TEXT("no quick hit and no tick draws a strike back"), Reading.OthersStruckBack, 0);
	TestEqual(TEXT("so the player lost seven of the creature's strike backs in six seconds"), Reading.PlayerLost,
			  7.0f * ThornsStrikeBackDamage, 0.05f);
	return true;
}

/**
 * THE OWNER'S RULING OF 2026-12-16, chosen as "Hits only": "Your attacks and skills set it off. Auras, burns, poison
 * and other damage-over-time effects don't." An aura's pulse is dealt as a hit, so the tick test never caught it, and
 * Conflagration's pulses set off 52% of the Thorns of Glass damage in the owner's log at levels 1-10.
 *
 * THE REAL ROW, GRANTED AND SWITCHED ON, so the reading is about the path a pulse really takes: `Pulse` deals it
 * through `HitTargets` and `ApplyHit`, which put the aura on the blow's context, and `IsAnAurasPulse` reads it there. A
 * hand-built blow could not show that the skill arrives. THE CONTROL AFTER: an ordinary hit from the same player is
 * struck back at once, which also shows the pulse did not use up the creature's attack interval.
 */
CATACLYSM_THORNS_TEST(FCataclysmAnswersHitsOnlyThornsAuraTest,
	"Cataclysm.AnswersHitsOnly.ThornsOfGlassDoesNotStrikeBackAnAurasPulse")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	UCataclysmAuraSkill* Aura = Player ? ThornsConflagration(Player) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned)
		|| !TestNotNull(TEXT("set-up: Conflagration granted and switched on. If null, DT_WeaponSkills may be old"), Aura))
	{
		return false;
	}

	const float CreatureBefore = ThornsHealthOf(Thorned);
	float Before = ThornsHealthOf(Player);
	TestEqual(TEXT("set-up: one pulse finds the creature 3 m away"), Aura->Pulse(), 1);
	if (!TestTrue(FString::Printf(TEXT("set-up: the pulse landed on the creature (%.2f)"),
								  CreatureBefore - ThornsHealthOf(Thorned)),
				  ThornsHealthOf(Thorned) < CreatureBefore))
	{
		return false;
	}
	TestEqual(TEXT("an aura's pulse is not struck back"), ThornsHealthOf(Player), Before, 0.001f);

	Before = ThornsHealthOf(Player);
	ThornsPlayerHits(Player, Thorned);
	TestEqual(TEXT("control: an ordinary hit straight after is struck back for a fifth of the creature's attack damage"),
			  Before - ThornsHealthOf(Player), ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * BEGUILING ANSWERS A HIT ONLY, the coordinating session's ruling of 2026-12-16 under the owner's consistency rule: an
 * effect that answers being struck answers hits, not damage over time ticks and not an aura's pulse. Until then a burn
 * ticking on a Beguiling creature charmed the player, because the charm was asked for every blow that took health.
 *
 * THE TICK AND THE PULSE FIRST, while nothing has charmed the player, so the charm's ten second cooldown cannot be what
 * refused them; THE CONTROL LAST: an ordinary hit charms.
 */
CATACLYSM_THORNS_TEST(FCataclysmAnswersHitsOnlyBeguilingTest,
	"Cataclysm.AnswersHitsOnly.BeguilingCharmsForAHitAndNotForATickOrAnAurasPulse")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Charmer = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), false);
	UCataclysmAuraSkill* Aura = Player ? ThornsConflagration(Player) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a creature"), Charmer)
		|| !TestNotNull(TEXT("set-up: Conflagration granted and switched on. If null, DT_WeaponSkills may be old"), Aura))
	{
		return false;
	}
	Charmer->ModifierRows.AddUnique(FName(UCataclysmEnemyModifiers::BeguilingRow));
	if (!TestFalse(TEXT("set-up: the player starts uncharmed"), ThornsCharmed(Player)))
	{
		return false;
	}

	FCataclysmHitDelivery OverTime;
	OverTime.bIsDamageOverTime = true;
	float CreatureBefore = ThornsHealthOf(Charmer);
	ThornsPlayerHits(Player, Charmer, OverTime);
	TestTrue(TEXT("set-up: the tick took health"), ThornsHealthOf(Charmer) < CreatureBefore);
	TestFalse(TEXT("a damage over time tick does not charm"), ThornsCharmed(Player));

	CreatureBefore = ThornsHealthOf(Charmer);
	TestEqual(TEXT("set-up: one pulse finds the creature 3 m away"), Aura->Pulse(), 1);
	TestTrue(TEXT("set-up: the pulse took health"), ThornsHealthOf(Charmer) < CreatureBefore);
	TestFalse(TEXT("an aura's pulse does not charm"), ThornsCharmed(Player));

	CreatureBefore = ThornsHealthOf(Charmer);
	ThornsPlayerHits(Player, Charmer);
	TestTrue(TEXT("set-up: the hit took health"), ThornsHealthOf(Charmer) < CreatureBefore);
	TestTrue(TEXT("control: an ordinary hit charms"), ThornsCharmed(Player));
	return true;
}

/**
 * FUNERAL PYRE ANSWERS A HIT ONLY, by the same ruling of 2026-12-16. A tick already raised no pyre (it is asked inside
 * the branch a tick never enters); an aura's pulse did. THE CONTROL AFTER: an ordinary hit raises one.
 */
CATACLYSM_THORNS_TEST(FCataclysmAnswersHitsOnlyFuneralPyreTest,
	"Cataclysm.AnswersHitsOnly.FuneralPyreRaisesNoPyreForAnAurasPulse")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Kindler = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), false);
	UCataclysmAuraSkill* Aura = Player ? ThornsConflagration(Player) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a creature"), Kindler)
		|| !TestNotNull(TEXT("set-up: Conflagration granted and switched on. If null, DT_WeaponSkills may be old"), Aura))
	{
		return false;
	}
	Kindler->ModifierRows.AddUnique(FName(UCataclysmEnemyModifiers::FuneralPyreRow));

	float CreatureBefore = ThornsHealthOf(Kindler);
	TestEqual(TEXT("set-up: one pulse finds the creature 3 m away"), Aura->Pulse(), 1);
	TestTrue(TEXT("set-up: the pulse took health"), ThornsHealthOf(Kindler) < CreatureBefore);
	TestEqual(TEXT("an aura's pulse raises no pyre"), ThornsPyresStanding(World), 0);

	CreatureBefore = ThornsHealthOf(Kindler);
	ThornsPlayerHits(Player, Kindler);
	TestTrue(TEXT("set-up: the hit took health"), ThornsHealthOf(Kindler) < CreatureBefore);
	TestEqual(TEXT("control: an ordinary hit raises one"), ThornsPyresStanding(World), 1);
	return true;
}

/**
 * A SKILL'S REPEATED BLOW IS A HIT, AND IS STRUCK BACK. Pyroclasm, the Demonic Greataxe's Ultimate, is a Strike row
 * with a Duration and an Interval: "Spin continuously for 3 seconds, dealing rapid hits". Each spin blow is dealt by
 * `HitTargets` with the strike on its context, as an aura's pulse is dealt with the aura, and with no damage over time
 * mark. So it is a hit by the game's own definition, and the ruling of 2026-12-16 ("Your attacks and skills set it
 * off") keeps it one. The simulation models Thorns of Glass on that line.
 *
 * THE BLOW IS BUILT AS THE SPIN BUILDS ONE, area and melee, with the real granted Pyroclasm on it; the spin itself is
 * not run, because a test world is never ticked. What the reading guards is that a skill on a blow's context that is
 * not an aura does not make the blow look like a pulse.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassSpinBlowTest,
	"Cataclysm.ThornsOfGlass.ASpinBlowOfAStrikeWithAnIntervalIsStruckBack")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	const FCataclysmWeaponSkill Row = ThornsRow(TEXT("Greataxe"), TEXT("Demonic"), ECataclysmAbilitySlot::Ultimate);
	if (!TestEqual(TEXT("set-up: the Demonic Greataxe Ultimate is Pyroclasm"), Row.Name, FString(TEXT("Pyroclasm")))
		|| !TestTrue(TEXT("set-up: a Strike"), Row.Shape == ECataclysmSkillShape::Strike)
		|| !TestTrue(FString::Printf(TEXT("set-up: it lasts and repeats: Duration %.2f, Interval %.2f"),
									 Row.Params.Duration, Row.Params.Interval),
					 Row.Params.Duration > 0.0f && Row.Params.Interval > 0.0f))
	{
		return false;
	}

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(2.0f * ThornsMetre, 0.0f, 0.0f), true);
	UCataclysmStrikeSkill* Spin = Player ? ThornsGranted<UCataclysmStrikeSkill>(Player, Row, /*bSwitchOn=*/false) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned)
		|| !TestNotNull(TEXT("set-up: Pyroclasm granted"), Spin))
	{
		return false;
	}

	FCataclysmHitDelivery SpinBlow;
	SpinBlow.bIsArea = true;
	SpinBlow.bIsMelee = true;
	SpinBlow.Skill = Spin;
	const float Before = ThornsHealthOf(Player);
	const float CreatureBefore = ThornsHealthOf(Thorned);
	ThornsPlayerHits(Player, Thorned, SpinBlow);
	TestTrue(TEXT("set-up: the spin blow landed"), ThornsHealthOf(Thorned) < CreatureBefore);
	TestEqual(TEXT("a spin blow is struck back for a fifth of the creature's attack damage"), Before - ThornsHealthOf(Player),
			  ThornsStrikeBackDamage, 0.01f);
	return true;
}

/**
 * A BLOCK ANSWERS HITS ONLY. The owner, 2026-12-21: "block chance has no cap. And doesn't stop dots", read under the
 * owner's ruling of 2026-12-16 that whatever answers being struck answers hits only, so neither a damage-over-time tick
 * nor an aura's pulse reaches the block roll. Until then a tick could be blocked.
 *
 * A CREATURE AT A BLOCK CHANCE OF 100, with the block roll pinned at 0 so every blow the step sees is blocked. Each blow
 * is sent twice, at a chance of 0 and then of 100, and the two are compared. THE PULSE IS A REAL CONFLAGRATION PULSE, so
 * the reading is about the path a pulse really takes (see `ThornsOfGlassDoesNotStrikeBackAnAurasPulse`). THE CONTROL
 * FIRST: a hit at a chance of 100 keeps half of itself, the base share a block removes.
 */
CATACLYSM_THORNS_TEST(FCataclysmAnswersHitsOnlyBlockTest,
	"Cataclysm.AnswersHitsOnly.ABlockStopsAHitAndNotATickOrAnAurasPulse")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	IConsoleVariable* BlockRoll = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.BlockRoll"));
	if (!TestNotNull(TEXT("set-up: the block roll's console variable"), BlockRoll))
	{
		return false;
	}
	const float RollBefore = BlockRoll->GetFloat();
	BlockRoll->Set(0.0f, ECVF_SetByConsole);
	ON_SCOPE_EXIT { BlockRoll->Set(RollBefore, ECVF_SetByConsole); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Blocker = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), false);
	UCataclysmAuraSkill* Aura = Player ? ThornsConflagration(Player) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a creature"), Blocker)
		|| !TestNotNull(TEXT("set-up: Conflagration granted and switched on. If null, DT_WeaponSkills may be old"), Aura))
	{
		return false;
	}

	const auto LostTo = [Blocker](const TFunctionRef<void()>& Blow)
	{
		const float Before = ThornsHealthOf(Blocker);
		Blow();
		return Before - ThornsHealthOf(Blocker);
	};
	const auto Blocking = [this, Blocker](float Chance)
	{
		ThornsSet(Blocker, Combat::GetBlockChanceAttribute(), Chance);
		const UAbilitySystemComponent* System = UCataclysmTargeting::AbilitySystemOf(Blocker);
		return TestEqual(TEXT("set-up: the creature's block chance"),
						 System ? System->GetNumericAttribute(Combat::GetBlockChanceAttribute()) : -1.0f, Chance, 0.001f);
	};
	FCataclysmHitDelivery OverTime;
	OverTime.bIsDamageOverTime = true;

	// THE CONTROL: A HIT.
	if (!Blocking(0.0f))
	{
		return false;
	}
	const float HitOpen = LostTo([Player, Blocker] { ThornsPlayerHits(Player, Blocker); });
	if (!Blocking(100.0f))
	{
		return false;
	}
	const float HitBlocked = LostTo([Player, Blocker] { ThornsPlayerHits(Player, Blocker); });
	if (!TestTrue(FString::Printf(TEXT("set-up: the hit took health (%.2f)"), HitOpen), HitOpen > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("control: a hit at a block chance of 100 is blocked and keeps half"), HitBlocked, HitOpen * 0.5f,
			  0.01f);

	// A TICK.
	Blocking(0.0f);
	const float TickOpen = LostTo([Player, Blocker, &OverTime] { ThornsPlayerHits(Player, Blocker, OverTime); });
	Blocking(100.0f);
	const float TickAtFull = LostTo([Player, Blocker, &OverTime] { ThornsPlayerHits(Player, Blocker, OverTime); });
	if (!TestTrue(FString::Printf(TEXT("set-up: the tick took health (%.2f)"), TickOpen), TickOpen > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("a tick is never blocked"), TickAtFull, TickOpen, 0.01f);

	// AN AURA'S PULSE, last, since a pulse may lay its aura's ailments.
	Blocking(0.0f);
	const float PulseOpen = LostTo([Aura] { Aura->Pulse(); });
	Blocking(100.0f);
	const float PulseAtFull = LostTo([Aura] { Aura->Pulse(); });
	if (!TestTrue(FString::Printf(TEXT("set-up: the pulse took health (%.2f)"), PulseOpen), PulseOpen > 0.0f))
	{
		return false;
	}
	TestEqual(TEXT("an aura's pulse is never blocked"), PulseAtFull, PulseOpen, 0.01f);
	return true;
}

/**
 * AN AURA'S PULSE OPENS NO HIT-TAKEN WINDOW AND RAISES NO `hit_taken`. The owner, 2026-12-21: "yes, ignore dot", with an
 * aura's pulse read as a tick is. No creature holds an aura skill, so a pulse lands only on a creature, which wears no
 * rows; this reads the window itself, which the event is raised beside, through the attribute set's own call to
 * `NoteHitTaken`. A REAL CONFLAGRATION PULSE, as `ThornsOfGlassDoesNotStrikeBackAnAurasPulse` sends one. THE CONTROL: a
 * hit opens the window.
 */
CATACLYSM_THORNS_TEST(FCataclysmAnswersHitsOnlyPulseHitTakenTest,
	"Cataclysm.AnswersHitsOnly.AnAurasPulseOpensNoHitTakenWindowAndAHitDoes")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Struck = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), false);
	UCataclysmAuraSkill* Aura = Player ? ThornsConflagration(Player) : nullptr;
	const UCataclysmAbilitySystemComponent* System =
		Struck ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Struck)) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a creature"), Struck)
		|| !TestNotNull(TEXT("set-up: this project's ability system on the creature"), System)
		|| !TestNotNull(TEXT("set-up: Conflagration granted and switched on. If null, DT_WeaponSkills may be old"), Aura))
	{
		return false;
	}
	if (!TestEqual(TEXT("set-up: no window open before any blow"), System->SecondsSinceHitTaken(), -1.0f, 0.001f))
	{
		return false;
	}

	const float HealthBeforePulse = ThornsHealthOf(Struck);
	Aura->Pulse();
	if (!TestTrue(TEXT("set-up: the pulse took health"), ThornsHealthOf(Struck) < HealthBeforePulse))
	{
		return false;
	}
	TestEqual(TEXT("an aura's pulse opens no hit-taken window"), System->SecondsSinceHitTaken(), -1.0f, 0.001f);

	// THE CONTROL: A HIT OPENS IT.
	const float HealthBeforeHit = ThornsHealthOf(Struck);
	ThornsPlayerHits(Player, Struck);
	if (!TestTrue(TEXT("set-up: the hit took health"), ThornsHealthOf(Struck) < HealthBeforeHit))
	{
		return false;
	}
	TestEqual(TEXT("control: a hit opens the hit-taken window"), System->SecondsSinceHitTaken(), 0.0f, 0.001f);
	return true;
}

/**
 * A CREATURE CARRYING FEASTING GAINS A STACK FROM A HIT AND NOT FROM A TICK OR AN AURA'S PULSE. "This enemy gains a stack
 * of "Feasting" every time it is hit"; the owner, 2026-12-21: "yes, ignore dot", with an aura's pulse read as a tick is.
 * Until then `UCataclysmStacks::NoteDamageTaken` granted one for any blow that took health. The buff is put on as its
 * tag, which is all the grant asks. A REAL TICK AND A REAL CONFLAGRATION PULSE, through the attribute set. THE CONTROL: a
 * hit gives one.
 */
CATACLYSM_THORNS_TEST(FCataclysmAnswersHitsOnlyFeastTest,
	"Cataclysm.AnswersHitsOnly.AFeastingCreatureGainsAStackFromAHitAndNotFromATickOrAnAurasPulse")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	const CataclysmTestWorld::FScopedCritRoll NeverCritical(100.0f);

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Feaster = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), false);
	UCataclysmAuraSkill* Aura = Player ? ThornsConflagration(Player) : nullptr;
	UCataclysmAbilitySystemComponent* System =
		Feaster ? Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Feaster)) : nullptr;
	const FGameplayTag Feasting = UCataclysmSkillShapes::StatusTagFor(TEXT("Feasting"));
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a creature"), Feaster)
		|| !TestNotNull(TEXT("set-up: this project's ability system on the creature"), System)
		|| !TestNotNull(TEXT("set-up: Conflagration granted and switched on. If null, DT_WeaponSkills may be old"), Aura)
		|| !TestTrue(TEXT("set-up: Feasting's status tag"), Feasting.IsValid()))
	{
		return false;
	}
	System->AddLooseGameplayTag(Feasting);
	const auto Feasts = [System]() { return UCataclysmStacks::Held(System, ECataclysmStackKind::Feast); };

	FCataclysmHitDelivery OverTime;
	OverTime.bIsDamageOverTime = true;
	const float HealthBeforeTick = ThornsHealthOf(Feaster);
	ThornsPlayerHits(Player, Feaster, OverTime);
	if (!TestTrue(TEXT("set-up: the tick took health"), ThornsHealthOf(Feaster) < HealthBeforeTick))
	{
		return false;
	}
	TestEqual(TEXT("a tick gives Feasting no stack"), Feasts(), 0);

	const float HealthBeforePulse = ThornsHealthOf(Feaster);
	Aura->Pulse();
	if (!TestTrue(TEXT("set-up: the pulse took health"), ThornsHealthOf(Feaster) < HealthBeforePulse))
	{
		return false;
	}
	TestEqual(TEXT("an aura's pulse gives Feasting no stack"), Feasts(), 0);

	// THE CONTROL: A HIT GIVES ONE.
	const float HealthBeforeHit = ThornsHealthOf(Feaster);
	ThornsPlayerHits(Player, Feaster);
	if (!TestTrue(TEXT("set-up: the hit took health"), ThornsHealthOf(Feaster) < HealthBeforeHit))
	{
		return false;
	}
	TestEqual(TEXT("control: a hit gives Feasting one stack"), Feasts(), 1);
	return true;
}

/**
 * IT CANNOT KILL YOU. The owner's ruling of 2026-12-21: "thorns of glass is still ridiculous. I think we just need to
 * make it so it can't kill you." A strike-back of five times the player's health leaves the player at exactly 1 health,
 * alive. THE CONTROL is the creature's attack damage read back, so a fifth of it was lethal had nothing saved it.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassCannotKillTest,
	"Cataclysm.ThornsOfGlass.AStrikeBackLargerThanThePlayersHealthLeavesExactlyOne")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(5.0f * ThornsPlayerHealth));
	if (!TestTrue(TEXT("control: a fifth of the creature's attack damage is five times the player's health"),
				  UCataclysmTargeting::AbilitySystemOf(Thorned)->GetNumericAttribute(Combat::GetAttackDamageAttribute())
					  >= 25.0f * ThornsHealthOf(Player)))
	{
		return false;
	}

	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("**the strike-back leaves the player at exactly 1 health**"), ThornsHealthOf(Player), 1.0f, 0.001f);
	TestFalse(TEXT("**and the player is alive**"), UCataclysmSkillEffects::IsDead(Player));

	// AND A SECOND ONE AT 1 HEALTH LEAVES 1 STILL.
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("a second strike-back at 1 health leaves 1"), ThornsHealthOf(Player), 1.0f, 0.001f);
	TestFalse(TEXT("and the player is still alive"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

/** A strike-back smaller than the player's health takes a fifth of the creature's attack damage, whole. */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassSmallStrikeBackTest,
	"Cataclysm.ThornsOfGlass.AStrikeBackSmallerThanThePlayersHealthIsUnchanged")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	const float Strength = ThornsPlayerHealth - 100.0f;
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(Strength));

	const float Before = ThornsHealthOf(Player);
	const float Took = UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(FString::Printf(TEXT("**the strike-back takes its whole %.0f**"), Strength), Before - ThornsHealthOf(Player),
			  Strength, 0.01f);
	TestEqual(TEXT("and says so"), Took, Strength, 0.01f);
	TestEqual(TEXT("leaving the player 100"), ThornsHealthOf(Player), 100.0f, 0.01f);
	return true;
}

/**
 * A MINION IS NOT "YOU": a strike-back that would empty a minion's health still kills it. THE CONTROL is the same
 * creature's strike-back on the player, which leaves 1.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassKillsAMinionTest,
	"Cataclysm.ThornsOfGlass.AMinionCanStillBeKilledByAStrikeBack")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	ACataclysmMinion* Imp = Player ? ACataclysmMinion::Spawn(Player, FVector(0.0f, 4.0f * ThornsMetre, 0.0f),
		/*Lifetime=*/60.0f, /*bBurns=*/false, /*TypeName=*/TEXT("Imp")) : nullptr;
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned)
		|| !TestNotNull(TEXT("set-up: the player's minion"), Imp))
	{
		return false;
	}
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(5.0f * ThornsPlayerHealth));
	if (!TestTrue(FString::Printf(TEXT("set-up: the minion has health (%.0f) below the strike-back"), ThornsHealthOf(Imp)),
				  ThornsHealthOf(Imp) > 0.0f && ThornsHealthOf(Imp) < ThornsPlayerHealth))
	{
		return false;
	}

	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("control: the same strike-back leaves the player 1"), ThornsHealthOf(Player), 1.0f, 0.001f);

	const float ImpTook = UCataclysmRetaliation::StrikeBack(Thorned, Imp);
	AddInfo(FString::Printf(TEXT("the strike-back took %.2f of the minion's health"), ImpTook));
	const bool bImpGone = !IsValid(Imp);
	TestTrue(TEXT("**the strike-back kills the minion**"), bImpGone || UCataclysmSkillEffects::IsDead(Imp));
	if (!bImpGone)
	{
		TestTrue(TEXT("**and empties its health**"), ThornsHealthOf(Imp) <= 0.0f);
	}
	return true;
}

/**
 * ONLY THE STRIKE-BACK: the same creature's ordinary blow still kills the player. THE CONTROL is its
 * strike-back first, which leaves 1, on a second player at full health.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassOrdinaryHitKillsTest,
	"Cataclysm.ThornsOfGlass.AnOrdinaryHitByTheSameCreatureCanStillKillThePlayer")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(5.0f * ThornsPlayerHealth));

	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("control: the creature's strike-back leaves the player 1"), ThornsHealthOf(Player), 1.0f, 0.001f);
	ThornsHeal(Player);

	FCataclysmHitDelivery Ordinary;
	Ordinary.bCarriesNoAilmentChance = true;
	UCataclysmSkillEffects::ApplyHit(Thorned, Player, /*DamagePercent=*/100.0f, FGameplayTagContainer(), Ordinary);
	TestEqual(TEXT("**the same creature's ordinary blow empties the player's health**"), ThornsHealthOf(Player), 0.0f,
			  0.001f);
	TestTrue(TEXT("**and the player is dead**"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

/**
 * NOR AN AILMENT THAT COULD: a strike-back carries no ailment chance, ruled by the coordinating session on 2026-12-21,
 * because a bleed it laid would tick on and could kill. A creature given a 100% chance to bleed lays none with its
 * strike-back. THE CONTROL is its ordinary blow, which does lay one.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassNoAilmentTest,
	"Cataclysm.ThornsOfGlass.AStrikeBackFromACreatureWithAnAilmentChanceAppliesNoAilment")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmPlayerCharacter* Other = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	if (!TestNotNull(TEXT("set-up: a player"), Player) || !TestNotNull(TEXT("set-up: a second player"), Other)
		|| !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	ThornsSet(Thorned, Combat::GetBleedChanceAttribute(), 100.0f);

	UCataclysmSkillEffects::ApplyHit(Thorned, Other, /*DamagePercent=*/100.0f, FGameplayTagContainer(),
									 FCataclysmHitDelivery());
	if (!TestTrue(TEXT("control: the creature's ordinary blow lays a bleed"),
				  UCataclysmDebuffs::IsBleeding(UCataclysmTargeting::AbilitySystemOf(Other))))
	{
		return false;
	}

	const float Took = UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestTrue(FString::Printf(TEXT("set-up: the strike-back landed (%.2f)"), Took), Took > 0.0f);
	TestFalse(TEXT("**the strike-back lays no bleed**"),
			  UCataclysmDebuffs::IsBleeding(UCataclysmTargeting::AbilitySystemOf(Player)));
	return true;
}

/**
 * NOR DAMAGE THAT ARRIVES LATER: the row "25%-50% of damage taken is dealt over 4-8 seconds" does not delay a strike-back
 * on the player, ruled by the coordinating session on 2026-12-21 under the owner's delegation, because what is drained
 * later can kill. The player wears the row at 50% over 8 seconds. THE CONTROL is the creature's ordinary blow on a second
 * player wearing the same row: half lands and half is owed.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassNotDelayedTest,
	"Cataclysm.ThornsOfGlass.AStrikeBackOnAPlayerWhoseDamageIsDelayedLandsAtOnceAndLeavesOne")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmPlayerCharacter* Other = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	UCataclysmAbilitySystemComponent* PlayerSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	UCataclysmAbilitySystemComponent* OtherSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Other));
	if (!TestNotNull(TEXT("set-up: a player's ability system"), PlayerSystem)
		|| !TestNotNull(TEXT("set-up: a second player's ability system"), OtherSystem)
		|| !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	ThornsWearDelayedDamage(PlayerSystem, 50.0f, 8.0f);
	ThornsWearDelayedDamage(OtherSystem, 50.0f, 8.0f);

	constexpr float Small = 1000.0f;
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), Small);
	FCataclysmHitDelivery Ordinary;
	Ordinary.bCarriesNoAilmentChance = true;
	UCataclysmSkillEffects::ApplyHit(Thorned, Other, /*DamagePercent=*/100.0f, FGameplayTagContainer(), Ordinary);
	if (!TestEqual(TEXT("control: half of the creature's ordinary blow lands at once"), ThornsPlayerHealth - ThornsHealthOf(Other),
				   0.5f * Small, 0.05f)
		|| !TestEqual(TEXT("control: and the other half is owed"), OtherSystem->DelayedDamageOwed(), 0.5f * Small, 0.05f))
	{
		return false;
	}

	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(Small));
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("**the whole strike-back lands at once**"), ThornsPlayerHealth - ThornsHealthOf(Player), Small, 0.05f);
	TestEqual(TEXT("**and nothing is owed**"), PlayerSystem->DelayedDamageOwed(), 0.0f, 0.0f);

	// ONE AND A HALF TIMES THE PLAYER'S HEALTH, which the row would bring under the health held: 0.75 now and 0.75 later.
	ThornsHeal(Player);
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(1.5f * ThornsPlayerHealth));
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("**a strike-back of 1.5 times the player's health leaves exactly 1**"), ThornsHealthOf(Player), 1.0f, 0.001f);
	TestEqual(TEXT("and nothing is owed"), PlayerSystem->DelayedDamageOwed(), 0.0f, 0.0f);

	// AND TWO THAT ONLY TOGETHER EXCEED IT.
	ThornsHeal(Player);
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(0.6f * ThornsPlayerHealth));
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("**two strike-backs of 0.6 times the player's health leave exactly 1**"), ThornsHealthOf(Player), 1.0f,
			  0.001f);

	// PAST THE ROW'S 8 SECONDS, DRAINED AS THE REGENERATION STEP DRAINS IT.
	World->TimeSeconds += 9.0f;
	TestEqual(TEXT("nine seconds later nothing is drained"), UCataclysmDelayedDamage::DrainStep(Player), 0.0f, 0.0f);
	TestFalse(TEXT("**and the player is alive**"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

/**
 * NOR AS A BLEED: while the Masochist's The Breaking Point turns damage into Bleeding, a strike-back on the player lands
 * at once and lays none, ruled as the test above is. Converted blows are each a bleed of their own and add up, so two
 * could kill. THE CONTROL is the creature's ordinary blow on a second player with the window open, which takes no health
 * at once and leaves a bleed.
 */
CATACLYSM_THORNS_TEST(FCataclysmThornsOfGlassNotConvertedTest,
	"Cataclysm.ThornsOfGlass.AStrikeBackOnAPlayerTurningDamageIntoBleedingLandsAtOnceAndLeavesOne")
{
	using namespace CataclysmThornsOfGlassTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };

	ACataclysmPlayerCharacter* Player = SpawnThornsPlayer(World);
	ACataclysmPlayerCharacter* Other = SpawnThornsPlayer(World);
	ACataclysmEnemyCharacter* Thorned = SpawnThornsCreature(World, FVector(3.0f * ThornsMetre, 0.0f, 0.0f), true);
	UCataclysmAbilitySystemComponent* PlayerSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Player));
	UCataclysmAbilitySystemComponent* OtherSystem =
		Cast<UCataclysmAbilitySystemComponent>(UCataclysmTargeting::AbilitySystemOf(Other));
	if (!TestNotNull(TEXT("set-up: a player's ability system"), PlayerSystem)
		|| !TestNotNull(TEXT("set-up: a second player's ability system"), OtherSystem)
		|| !TestNotNull(TEXT("set-up: a thorned creature"), Thorned))
	{
		return false;
	}
	PlayerSystem->NoteDamageConversionStarted(/*WindowSeconds=*/4.0f, /*CooldownSeconds=*/10.0f);
	OtherSystem->NoteDamageConversionStarted(/*WindowSeconds=*/4.0f, /*CooldownSeconds=*/10.0f);
	if (!TestTrue(TEXT("set-up: both players are turning damage into Bleeding"),
				  PlayerSystem->IsConvertingDamageToBleeding() && OtherSystem->IsConvertingDamageToBleeding()))
	{
		return false;
	}

	constexpr float Small = 1000.0f;
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), Small);
	FCataclysmHitDelivery Ordinary;
	Ordinary.bCarriesNoAilmentChance = true;
	UCataclysmSkillEffects::ApplyHit(Thorned, Other, /*DamagePercent=*/100.0f, FGameplayTagContainer(), Ordinary);
	if (!TestEqual(TEXT("control: the creature's ordinary blow takes no health at once"), ThornsHealthOf(Other),
				   ThornsPlayerHealth, 0.05f)
		|| !TestTrue(TEXT("control: and leaves a bleed"), UCataclysmDebuffs::IsBleeding(OtherSystem)))
	{
		return false;
	}

	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(Small));
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("**the whole strike-back lands at once**"), ThornsPlayerHealth - ThornsHealthOf(Player), Small, 0.05f);
	TestFalse(TEXT("**and leaves no bleed**"), UCataclysmDebuffs::IsBleeding(PlayerSystem));

	ThornsHeal(Player);
	ThornsSet(Thorned, Combat::GetAttackDamageAttribute(), ThornsAttackDamageForAStrikeBackOf(5.0f * ThornsPlayerHealth));
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	UCataclysmRetaliation::StrikeBack(Thorned, Player);
	TestEqual(TEXT("**two of five times the player's health leave exactly 1**"), ThornsHealthOf(Player), 1.0f, 0.001f);
	TestFalse(TEXT("**with no bleed to take the last of it**"), UCataclysmDebuffs::IsBleeding(PlayerSystem));
	TestFalse(TEXT("**and the player is alive**"), UCataclysmSkillEffects::IsDead(Player));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
