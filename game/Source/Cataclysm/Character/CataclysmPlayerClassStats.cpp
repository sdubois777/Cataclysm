// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPlayerClassStats.h"
#include "Cataclysm.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "Character/CataclysmCharacterCreation.h"
#include "Character/CataclysmPassiveTree.h"
#include "AbilitySystem/CataclysmClassResourceAttributeSet.h"
#include "AbilitySystem/CataclysmCombatAttributeSet.h"
// For the two damage-taken stat names and their base of 100. Issue #1026.
#include "AbilitySystem/CataclysmDamageCalculation.h"
// For the name of the stat Dominion grants, shared with the comparison that
// reads it rather than spelled a second time here. Issue #1718.
#include "AbilitySystem/CataclysmCommand.h"
// For the base of The Breaking Point's conversion window. Issue #1025.
#include "AbilitySystem/CataclysmDamageConversion.h"
// For the per-cast Fervour stat name. Issue #1051.
#include "AbilitySystem/CataclysmFervour.h"
// For the base of the leech pay-out rate. Ruled 2026-10-07.
#include "AbilitySystem/CataclysmLeech.h"
#include "AbilitySystem/CataclysmPrimaryAttributeSet.h"
// For the names of the three regeneration rates, shared with the code that asks
// for them rather than spelled a second time here. Issue #1038.
#include "AbilitySystem/CataclysmRegeneration.h"
// For the stat name the skill lock is recorded under. Issue #41,
// slice 3: the map below uses the constant rather than a second
// spelling of the name.
#include "AbilitySystem/CataclysmSkillSlots.h"
// For the two stagger stat names and the 100 that is a normal stagger's
// length, shared with `ApplyStagger` which reads them rather than spelled a
// second time here. Issue #45.
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmResistanceAttributeSet.h"
// For the three retaliation stat names, shared with the code that reads them
// rather than spelled a second time here. Issues #1047 and #1048.
#include "AbilitySystem/CataclysmRetaliation.h"
// For the stat naming how long a lasting effect on the character runs.
// Issue #1033.
#include "AbilitySystem/CataclysmDebuffs.h"
// For the ailment table, which holds the name of each magnitude stat, and for
// the 100 that is a normal magnitude. The bases below are derived from that
// table rather than spelled a second time here. Issue #1767.
#include "AbilitySystem/CataclysmAilments.h"
// For the two stat names behind a debuff spreading. Issues #1057 and #1058.
#include "AbilitySystem/CataclysmContagion.h"
// For the flag saying a character's skills cost no health. Issue #1051.
#include "AbilitySystem/CataclysmSkillTemplate.h"
// For the two flags Rock Bottom grants, and the two Carnivore grants.
// Issues #1069 and #1071.
#include "AbilitySystem/CataclysmHealthDebt.h"
#include "AbilitySystem/CataclysmStacks.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Character/CataclysmClassStats.h"
// For the stat name saying nothing may lower a character's movement speed,
// which lives on the class that reads it. Issue #1515.
#include "Character/CataclysmPlayerCharacter.h"
#include "Player/CataclysmPlayerState.h"
#include "Items/CataclysmItem.h"
#include "Engine/DataTable.h"
#include "Engine/Engine.h"
#include "HAL/IConsoleManager.h"

const TCHAR* UCataclysmPlayerClassStats::ClassStatsAssetPath =
	TEXT("/Game/Data/DT_ClassStats.DT_ClassStats");

const TCHAR* UCataclysmPlayerClassStats::AttributesAssetPath =
	TEXT("/Game/Data/DT_Attributes.DT_Attributes");

const TCHAR* UCataclysmPlayerClassStats::MinionScalingAssetPath =
	TEXT("/Game/Data/DT_MinionScaling.DT_MinionScaling");

const FString UCataclysmPlayerClassStats::StartingClassName = TEXT("Ravager");

namespace
{
	/**
	 * Which class stat line the player starts on.
	 *
	 * A STRING RATHER THAN AN INDEX, because the row names in
	 * game/Data/ClassStats.csv are what UCataclysmClassStats::BaseFor takes and
	 * an index would be a second ordering that could disagree with the table.
	 *
	 * IT WAS `Default` UNTIL 2026-08-24 AND THAT MADE THE GAME UNPLAYABLE.
	 * `Default` is the shared line every class inherits from, and it carries no
	 * defensive layer at all -- no armour, no resistance, no block, no flat
	 * damage reduction and no leech. There is no class selection screen, so
	 * every character anybody has ever pressed Play on sat on it.
	 *
	 * Measured for issue #806: against the pack of ten Imps the sandbox places,
	 * at the level below, a character on the shared line dies with four Imps
	 * still standing even while using every skill on cooldown. All three real
	 * classes survive the same fight. That is the whole of the difference
	 * between the game being playable and not.
	 *
	 * THE RAVAGER RATHER THAN ONE OF THE OTHER TWO, because a character starts
	 * holding a two-handed Greataxe and the design calls the Ravager "a
	 * frontline aggressor... the most armor of the three, flat damage
	 * reduction, enough leech to hold a line". The starting weapon and the
	 * starting class should not disagree about what the character is.
	 *
	 * `tools/tests/test_the_starting_character_survives_a_pack.py` measures the
	 * fight and fails if this name is changed to a line that cannot win it.
	 */
	// EMPTY BY DEFAULT SINCE ISSUE #932 (2026-11-27): empty means "decided by the
	// character", `ClassFor`; `ChosenClass` still answers `StartingClassName`
	// for empty, so a caller with no character in hand is unchanged.
	TAutoConsoleVariable<FString> CVarPlayerClass(
		TEXT("Cataclysm.PlayerClass"),
		TEXT(""),
		TEXT("Which row of game/Data/ClassStats.csv the player stands on, set by "
			 "hand: Default, or a class name such as Bulwark or Ravager. Empty, the "
			 "default, lets the character decide: the class with the most passive "
			 "points, or with none spent the first class of the damage type chosen "
			 "at creation. Read when the stat line is applied, so press Play again "
			 "after changing it."),
		ECVF_Default);

	/**
	 * The level of a character that nothing made or loaded.
	 *
	 * IT WAS THE ONLY LEVEL BEFORE LEVELLING EXISTED, and it is now the level a
	 * character has until it gains one or loads a save:
	 * `ACataclysmPlayerState::GetCharacterLevel` reads it until then.
	 *
	 * NOT A NEW CHARACTER'S. The New character screen's character is made at
	 * level 1 (`ACataclysmGameMode::MakeThePendingCharacter`, issue #2744), so
	 * this decides the sandbox's character and an automation test's.
	 *
	 * A CHANGE DURING PLAY APPLIES OR SAYS WHY NOT. Issue #1540, ruled
	 * 2026-10-29, a judgement: see `ACataclysmPlayerState::StartingLevelChanged`.
	 */
	TAutoConsoleVariable<int32> CVarPlayerLevel(
		TEXT("Cataclysm.PlayerLevel"),
		UCataclysmPlayerClassStats::DefaultLevel,
		TEXT("The level of a character that nothing made or loaded, 1 to 100: "
			 "the sandbox's and an automation test's. A character the New "
			 "character screen makes starts at level 1 and does not read it. A "
			 "character that has not yet gained a level or loaded a save takes a "
			 "change at once: its stat line is resolved again at the new level "
			 "and the log says so. A character whose level is settled keeps it, "
			 "and the log warns that nothing changed."),
		ECVF_Default);

	/** What a change to `Cataclysm.PlayerLevel` does to the characters in play. Issue #1540. */
	void CataclysmPlayerLevelChanged(IConsoleVariable* /*Variable*/)
	{
		// NOTHING BEFORE THE OBJECT SYSTEM IS UP: a value set from a
		// configuration file at start-up arrives before there is anything to
		// look for.
		if (!UObjectInitialized() || !GEngine)
		{
			return;
		}
		ACataclysmPlayerState::StartingLevelChanged();
	}

	/**
	 * Binds the callback once, when this file's statics are made.
	 *
	 * DEFINED AFTER `CVarPlayerLevel` ON PURPOSE, for the reason
	 * `StartingClassName` is defined before `CVarPlayerClass`: statics in one
	 * file are made in the order they are written.
	 */
	const struct FCataclysmPlayerLevelChangeHook
	{
		FCataclysmPlayerLevelChangeHook()
		{
			CVarPlayerLevel.AsVariable()->SetOnChangedCallback(
				FConsoleVariableDelegate::CreateStatic(&CataclysmPlayerLevelChanged));
		}
	} CataclysmPlayerLevelChangeHook;

	/**
	 * Kept alive deliberately, the same way the damage type colour table is.
	 * Nothing else references the asset, so garbage collection would otherwise
	 * be free to take it back and the next possession would pay the load again.
	 */
	TWeakObjectPtr<const UDataTable> CachedClassStats;

	/** The same, for the table saying what one attribute point is worth. */
	TWeakObjectPtr<const UDataTable> CachedAttributes;

	/** And for the one saying what an attribute point is worth to a minion. */
	TWeakObjectPtr<const UDataTable> CachedMinionScaling;
}

const UDataTable* UCataclysmPlayerClassStats::LoadTable()
{
	if (CachedClassStats.IsValid())
	{
		return CachedClassStats.Get();
	}

	const UDataTable* Table = LoadObject<UDataTable>(nullptr, ClassStatsAssetPath);
	if (Table)
	{
		const_cast<UDataTable*>(Table)->AddToRoot();
		CachedClassStats = Table;
	}
	return Table;
}

void UCataclysmPlayerClassStats::MergeAttributeBases(
	const FCataclysmAttributePoints& Points, TMap<FName, float>& Bases)
{
	for (const FString& Name : FCataclysmAttributePoints::Names())
	{
		Bases.Add(FName(*Name), static_cast<float>(Points.PointsIn(Name)));
	}
}

const UDataTable* UCataclysmPlayerClassStats::LoadAttributeTable()
{
	if (CachedAttributes.IsValid())
	{
		return CachedAttributes.Get();
	}

	const UDataTable* Table = LoadObject<UDataTable>(nullptr, AttributesAssetPath);
	if (!Table)
	{
		// LOUD, BECAUSE THE SYMPTOM IS SILENT. Without this table every one of
		// the eight attributes still resolves and still gets written, and every
		// stat they scale simply comes out at its base -- a character that
		// spent a hundred points and shows nothing for them. Issue #897 is what
		// that looked like when the wiring was missing instead of the asset.
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s could not be loaded, so attribute points will contribute "
				 "nothing to any stat. It is generated from the Attributes "
				 "sheet into game/Data/Attributes.csv."), AttributesAssetPath);
		return nullptr;
	}

	const_cast<UDataTable*>(Table)->AddToRoot();
	CachedAttributes = Table;
	return Table;
}

const UDataTable* UCataclysmPlayerClassStats::LoadMinionScalingTable()
{
	if (CachedMinionScaling.IsValid())
	{
		return CachedMinionScaling.Get();
	}

	const UDataTable* Table = LoadObject<UDataTable>(nullptr, MinionScalingAssetPath);
	if (!Table)
	{
		// LOUD, FOR THE REASON `LoadAttributeTable` GIVES. Without this table a
		// summoner's Spirit and Agility reach no minion, and nothing else would
		// say so: every minion simply deals its own figure. Issue #340.
		UE_LOG(LogCataclysm, Warning,
			TEXT("%s could not be loaded, so a summoner's attributes will raise "
				 "no minion's damage. It is generated from the Minion Scaling "
				 "sheet into game/Data/MinionScaling.csv."), MinionScalingAssetPath);
		return nullptr;
	}

	const_cast<UDataTable*>(Table)->AddToRoot();
	CachedMinionScaling = Table;
	return Table;
}

const TArray<FString>& UCataclysmPlayerClassStats::StatsWithNoAttribute()
{
	// A PLAIN FILE-SCOPE-LIFETIME STATIC IS SAFE HERE, unlike `StatToAttribute`
	// below, because these are strings rather than reflected properties. There
	// is nothing to look up and nothing that has to be ready first.
	//
	// THE ORDER IS THE ORDER A READER MEETS THEM: damage, then health, then
	// attack speed, then the two an exploding minion needs, then the one that
	// says whose a minion's hits are, then mana on hit, which is not a minion's
	// and arrived with issue #1791, and last what a skill costs. Nothing depends
	// on the order; it is stated so that a diff adding a name is obviously an
	// addition rather than a reshuffle.
	//
	// EACH LINE SAYS WHAT READS IT AND WHAT IT READS, because they are not all
	// read for the same thing. This comment named a count of them until
	// 2026-09-17, by which time the count was three short: a list that grows is
	// not a list to count in prose.
	static const TArray<FString> Stats = {
		// Increases, read by ACataclysmMinion::AttackTarget at the blow.
		TEXT("minion_damage"),
		// Increases, read by ACataclysmMinion::Spawn at the summoning.
		TEXT("minion_health"),
		// Increases, read by ACataclysmMinion::Spawn at the summoning, on the
		// lifetime the summoning skill states. Issue #1515, the Kept Longer node:
		// "+3% increased duration of what you summon per point".
		TEXT("minion_duration"),
		// Flat metres of reach on a melee strike, read by
		// UCataclysmSkillTemplate::MeleeReachBonusCm for the swing and for the
		// basic attack's walk into reach. Issue #1515, the Overreach keystone.
		TEXT("melee_reach_metres"),
		// How near a landed melee blow pulls what it strikes, in metres from the
		// attacker, read by UCataclysmSkillTemplate::MeleePullToWithinCm with the
		// skill's tags in LayTheLandedBlowsHolds. The owner's Ravager tree edit,
		// 2026-12-21: Overreach. No base.
		TEXT("melee_hits_pull_to_within_metres"),
		// Flat centimetres of reach on a melee strike, read by the same
		// function and added to the metres. The reach enchantment's stat since
		// issue #2883 (D8), so its roll is a whole number.
		TEXT("melee_reach_centimetres"),
		// Shared Ruin's two figures, read by ACataclysmMinion::DeathBlast off
		// the commander when a minion or thrall dies: the share of that
		// creature's maximum health dealt, and the radius in metres. Issue #1515.
		TEXT("minion_death_blast_percent_of_maximum_health"),
		TEXT("minion_death_blast_radius_metres"),
		// Nothing Stops It's two, read in
		// UCataclysmVitalAttributeSet::PostGameplayEffectExecute when a hit
		// would kill: the flag that a ready Ultimate is used instead, and the
		// seconds of no damage after it. 2026-12-22.
		TEXT("lethal_hit_uses_ultimate"),
		TEXT("damage_immunity_after_lethal_hit_seconds"),
		// Sacrificial Ward's seconds between wards, read in
		// UCataclysmVitalAttributeSet::PostGameplayEffectExecute when a blow
		// would break the energy shield: above zero means the keystone is held.
		// Issue #1515.
		TEXT("shield_break_destroys_minion_every_seconds"),
		// The flag that moves a skill's cost onto health and leaves the mana
		// pool alone, read by UCataclysmGameplayAbility::CostPool. Issue #2228.
		TEXT("skill_cost_paid_from_health"),
		// The health paid for each point of mana when mana cannot cover a
		// skill's cost, read by UCataclysmGameplayAbility::PoolPaying. Ruled
		// 2026-10-06: "Skills can spend HP instead of mana at a 3:1 ratio".
		TEXT("skill_cost_paid_from_health_when_short"),
		// "Each of your skills hits at most one enemy per use" (D1-1), a flag read
		// by UCataclysmAbilitySystemComponent::MayStrikeInThisUse and
		// UCataclysmSkillTemplate::HitEveryTarget. The new-code drawbacks'
		// slice 1, 2026-12-18.
		TEXT("one_enemy_per_use"),
		// "You cannot use the same skill twice in a row" (D1-2), a flag read by
		// UCataclysmSkillTemplate::RefusedAsTheSameSkillTwice. The same slice.
		TEXT("same_skill_twice_refused"),
		// "Your skills fire up to 15-30 degrees away from where you aim, at
		// random" (D3-4), the largest angle in degrees, read by
		// UCataclysmSkillTemplate::DrawThisUsesAimOffset. The same slice.
		TEXT("aim_offset_degrees"),
		// The flags by which the movement skill and the ultimate use themselves whenever they are ready (D1-4, D2-1, the
		// new-code drawbacks' slice 3, 2026-12-18), read by
		// UCataclysmAbilitySystemComponent::HoldsTheSlotThatUsesItself. No gameplay attribute and no base.
		TEXT("movement_skill_uses_itself_when_ready"),
		TEXT("ultimate_uses_itself_when_ready"),
		// "Your first hit against each enemy deals no damage" (D2-2), a flag read
		// by UCataclysmSkillEffects::ApplyHit. The new-code drawbacks' slice 6,
		// 2026-12-18.
		TEXT("first_hit_deals_no_damage"),
		// What a row does to the health every heal restores, up or down, read
		// by UCataclysmRegeneration::TopUp as its own multiplier. Ruled
		// 2026-10-06: Reaper's Embrace's first bonus.
		TEXT("healing_received"),
		// What a row does to the health a healing skill restores, and the
		// percentage of that health also given as energy shield. Read by
		// UCataclysmRegeneration::HealingSkillAmount and GiveHealingSkillShield,
		// which UCataclysmAuraSkill::NoteBlowTaken calls for Living Pyre and
		// UCataclysmRegeneration::ApplyStep calls for Blood Pyre. Ruled
		// 2026-10-09. Neither has a gameplay attribute or a base.
		TEXT("healing_skill_health_restored"),
		TEXT("healing_skill_health_as_energy_shield"),
		// FOUR MASOCHIST FIGURES FROM THE TREE REWORK THE PROJECT OWNER APPROVED
		// ON 2026-11-24, none with a gameplay attribute or a base:
		// Vessel of Plagues' switch, read by UCataclysmDebuffs::CountsTwiceOn for
		// the pipeline's count of debuffs carried ("each debuff on you counts
		// twice");
		TEXT("debuffs_carried_count_twice"),
		// Stigmata's switch, read by UCataclysmStigmata::AfterSettingAlight when
		// its holder sets an enemy alight ("you are set alight as well");
		TEXT("burn_self_on_burning_an_enemy"),
		// Unstable Aura's share of weapon damage, read by UCataclysmNova::Step;
		TEXT("nova_damage_of_weapon_damage"),
		// and Carnivore's extra seconds of Carnage, read by
		// UCataclysmStacks::CarnageExtraSeconds when a Carnage stack is granted.
		TEXT("carnage_stack_seconds"),
		// Above nought, applying a damage over time effect refreshes the
		// applier's others on that target, read by UCataclysmSkillEffects where
		// one is applied. Ruled 2026-10-06: Plague Doctor's six-piece bonus.
		TEXT("dot_application_refreshes_others"),
		// No Second Wind's radius in metres, read by
		// UCataclysmDebuffs::HoldAppliedNearbyStep: above zero, a Cripple or
		// Weaken the holder applied does not run down on an enemy that near.
		// Issue #1515.
		TEXT("applied_cripple_and_weaken_held_within_metres"),
		// Ground Down's radius, the share of both speeds a creature loses for
		// each second it has stayed inside, and the most it may lose, read by
		// UCataclysmDebuffs::GroundDownStep for the creatures near the holder.
		// Issue #1515, and the owner's Ravager tree edit of 2026-12-21.
		TEXT("enemies_near_slowed_within_metres"),
		TEXT("enemies_near_slowed_percent_per_second"),
		TEXT("enemies_near_slowed_most_percent"),
		// Wade In's radius and the share of weapon damage each enemy inside it
		// takes a second, read by FCataclysmWadeIn::Step. The owner's Ravager
		// tree edit, 2026-12-21.
		TEXT("enemies_near_damaged_within_metres"),
		TEXT("enemies_near_damaged_weapon_percent"),
		// Nothing Wasted's cap, as a share of the melee hit the store is added
		// to, read by UCataclysmAbilitySystemComponent::NoteMitigatedDamage and
		// SpendStoredMitigatedDamage. Issue #1515.
		TEXT("mitigated_damage_added_to_next_melee_cap_percent"),
		// The caps of the two stores of absorbed damage, each a share of the
		// hit its store is added to, read by
		// UCataclysmAbilitySystemComponent::NoteShieldAbsorbedDamage,
		// NoteSpellAbsorbedDamage and SpendStoredAbsorbedDamage. Ruled
		// 2026-10-07.
		TEXT("shield_absorbed_damage_added_to_next_attack_cap_percent"),
		TEXT("spell_absorbed_damage_added_to_next_attack_cap_percent"),
		// The most the temporary absorb can hold from overheal, as a percentage
		// of maximum health, read by
		// UCataclysmAbilitySystemComponent::NoteOverheal where
		// UCataclysmRegeneration::TopUp finds a heal of health did not all fit.
		// Ruled 2026-10-07. No gameplay attribute and no base.
		TEXT("overheal_absorb_percent_of_maximum_health"),
		// Percentage points off the health above which this character cannot
		// apply crowd control to an enemy, read by
		// UCataclysmSkillEffects::CrowdControlRefusedByHealthCeiling where a
		// stun, a knockdown, a fear or a displacement is applied. Ruled
		// 2026-10-07: "You cannot apply CC effects to enemies above 50% HP". A
		// reduction, so nought refuses nothing. No gameplay attribute and no base.
		TEXT("crowd_control_health_ceiling_reduction"),
		// Whether a worn row forbids this character to walk, read by
		// UCataclysmSkillEffects::CannotWalkByARow for the player controller's
		// refusal of a step. Ruled 2026-10-08: "You cannot move while channeling
		// any skill". A flag. No gameplay attribute and no base.
		TEXT("cannot_walk"),
		// Whether a landed hit cuts short the skills this character is using,
		// read by UCataclysmAbilitySystemComponent::NoteHitTaken once for each
		// running skill with that skill's tags. Ruled 2026-10-08: "Taking a hit
		// interrupts any skill currently being used" and "Taking damage while
		// channeling interrupts the channel immediately". A flag. No gameplay
		// attribute and no base.
		TEXT("hit_taken_cancels_skills"),
		// Whether the dungeon rule Suffering Aura takes no mana from this
		// character, read by
		// UCataclysmSkillEffects::ImmuneToSufferingAuraManaDrainByARow for the
		// one condition on the mana loss in
		// ACataclysmDungeonGameMode::StepSufferingAura. Ruled 2026-10-09, for
		// the first half of Mana Weaver's six-piece bonus: "You gain an aura
		// that makes you and nearby allies immune to all mana-draining
		// effects". That one rule's drain only, and the holder's only. A flag.
		// No gameplay attribute and no base.
		TEXT("suffering_aura_mana_drain_immunity"),
		// The chance in percent that a hit this character has taken makes it
		// immune to that hit's damage type, and the seconds the immunity lasts.
		// Read by UCataclysmAbilitySystemComponent::RollDamageTypeImmunityOnHit,
		// which UCataclysmVitalAttributeSet::PostGameplayEffectExecute calls
		// once a typed hit's health is written. Ruled 2026-10-12, for Shard of
		// Anarchy's six-piece bonus: "When you take damage, you have a 10%
		// chance to become immune to the damage type that hit you for 5
		// seconds". Either at nought opens nothing. No gameplay attribute and
		// no base.
		TEXT("damage_type_immunity_on_hit_chance"),
		TEXT("damage_type_immunity_on_hit_seconds"),
		// The seconds a worn row adds to a skill's wind-up, read by
		// UCataclysmSkillTemplate::SecondsUntilTheSwingConnects with the skill's
		// tags. Ruled 2026-10-08: "Point blank AOE skills have a 0.75-1.5 second
		// cast delay before firing". Seconds, not a flag; a figure below nought
		// adds nothing. No gameplay attribute and no base.
		TEXT("blow_delay_seconds"),
		// The share of this character's armour and resistances each of its
		// minions takes, in percent, read from the summoner by
		// UCataclysmDamageCalculation::Resolve at each blow a minion takes, with
		// the minion's own type tags. Ruled 2026-10-08: "Summoned minions
		// inherit 10%-25% of your armor and resistances". A percentage of two
		// figures the summoner already has. No gameplay attribute and no base.
		TEXT("minion_defences_percent_of_yours"),
		// Shared Blood's share of the summoner's maximum energy shield that each
		// minion has, read from the summoner by
		// UCataclysmRegeneration::SharedBloodStep. Issue #1515.
		TEXT("minion_energy_shield_percent_of_yours"),
		// Both Hands Full: a second two-handed weapon may go in the other hand,
		// read by UCataclysmEquipmentComponent::MayHoldTwoTwoHanded. Issue #1515.
		TEXT("two_handed_weapon_in_each_hand"),
		// Follow Through's seconds between repeats, read by
		// UCataclysmFollowThrough::NoteMeleeKill. Issue #1515.
		TEXT("melee_kill_repeats_attack_every_seconds"),
		// Nowhere to Run's radius, read by UCataclysmDebuffs::NowhereToRunStep and,
		// as a no-decay radius, by UCataclysmFervour::DecayStep. Issue #1515.
		TEXT("enemies_cannot_move_away_within_metres"),
		// Shoulder Through, above zero meaning held, read by
		// UCataclysmShoulderThrough::Step. Issue #1515.
		TEXT("moving_into_enemy_pushes_aside"),
		// Chorus, above zero meaning held, read by UCataclysmChorus::Repeat.
		// Issue #1515.
		TEXT("minions_repeat_your_skills"),
		// A Second Self, above zero meaning held, read by
		// UCataclysmSecondSelf::Step. Issue #1515.
		TEXT("minion_held_longest_becomes_your_equal"),
		// Set Stance's "cannot be knocked back", above zero meaning held, read
		// by UCataclysmSkillEffects::ApplyKnockback. Issue #1755.
		TEXT("knockback_suppressed"),
		// The block's two figures, read in UCataclysmDamageCalculation::Resolve
		// at the block step: the share a block removes, on a base of 50 that
		// `EngineSuppliedBases` states, and the chance it removes all of the hit.
		// Issue #1833 group E part 2.
		TEXT("block_damage_reduction"),
		TEXT("block_negation_chance"),
		// The Unbreakable Wall's flag: every block negates the whole hit, read in
		// UCataclysmDamageCalculation's block step. The owner's ruling of
		// 2026-11-25. No gameplay attribute and no base.
		TEXT("every_block_negates"),
		// The two chances a defender rolls against an incoming blow, in
		// UCataclysmVitalAttributeSet beside the no-damage window: a spell
		// absorbed, and a melee hit reflected whole as retaliation. Ruled
		// 2026-10-06.
		TEXT("spell_absorb_chance"),
		TEXT("melee_reflect_chance"),
		// The three Famine rows on potions, written by the dungeon floor rules and
		// read by UCataclysmPotions: Hard Mode's flag, Recession's share off
		// every kill, and Diminishing Returns' share off each drink. Issue #806.
		TEXT("potions_forbidden"),
		TEXT("potion_kill_charges_less_percent"),
		TEXT("potion_heal_less_percent_per_drink"),
		// Rendering Blows' share of the struck enemy's armour and its seconds,
		// read by UCataclysmAbilitySystemComponent::NoteLandedMeleeHitFrom on
		// every third landed melee hit on one enemy. Issue #1515.
		TEXT("third_melee_hit_armour_removed_percent"),
		TEXT("third_melee_hit_armour_removed_seconds"),
		// Increases, read by UCataclysmAilments::Apply where a Cripple or a
		// Weaken is created, and not where a spread copies one. Issue #1515,
		// the Deeper Hurt node: "+3% increased duration of Cripple and Weaken
		// you apply per point".
		TEXT("cripple_and_weaken_duration"),
		// Increases, read by UCataclysmCommand::AttackIntervalScaleFor.
		TEXT("minion_attack_speed"),
		// And the Necromancer's Hasty Dead, Called to Heel and Ringed in Bone, the Death trees' slice C6d1: a commanded
		// follower's walk speed (UCataclysmCommand), what a commanded defender takes of a blow
		// (UCataclysmDamageCalculation), and whether the character is immune to slows
		// (UCataclysmSkillTemplate::IsImmuneTo). No attribute and no base.
		TEXT("minion_movement_speed"),
		TEXT("minion_damage_taken"),
		// And the minion damage taken reduction affix (2026-12-19): a commanded defender's cut, summed and capped at
		// 50, read by UCataclysmDamageCalculation::MinionDamageTakenReductionPercent. No attribute and no base.
		TEXT("minion_damage_taken_reduction"),
		// And minion gear step 2's two (2026-12-19): the minion all resistances affix, read by
		// UCataclysmDamageCalculation::MinionAllResistancesFromCommander, and the minion life leech affix, read by
		// UCataclysmLeech::NoteMinionHit. No attribute and no base.
		TEXT("minion_all_resistances"),
		TEXT("minion_life_leech"),
		TEXT("immune_to_slow"),
		// And the War trees' three immunities, slice E1 (2026-11-27): whether the character is immune to all crowd
		// control, to a stun and to a stagger, each read by UCataclysmSkillTemplate::IsImmuneTo. No attribute and no base.
		TEXT("immune_to_crowd_control"),
		TEXT("immune_to_stun"),
		TEXT("immune_to_stagger"),
		// Whether a minion explodes when it dies, read by
		// ACataclysmMinion::HandleDeath. A flag: a row sets it to one.
		TEXT("minion_explodes_on_death"),
		// Increases, read by ACataclysmMinion::Explode, for both the summon
		// cap destroying the oldest and a death under the flag above.
		TEXT("minion_explosion_damage"),
		// Whether a minion's hits and kills are credited to its summoner, read
		// by ACataclysmMinion::HitsCountAsTheSummoners for
		// UCataclysmCombatEvents::NoteBlow. A flag: the Conduit keystone sets
		// it to one, and without it a minion's blow is the minion's own.
		TEXT("minion_hits_count_as_yours"),
		// A minion's own chance to apply each ailment, and the two magnitudes, read by
		// UCataclysmAilments::MinionChancesFor with the minion's type tags when its blow lands. Issue #3098, Part 6,
		// ruled 2026-12-06: one per ailment, each the player's own stat's name after "minion_", in the order of
		// UCataclysmAilments' kinds. Written out because tools/generate_datatables.py reads this list as text;
		// Cataclysm.MinionAilments.EveryMinionAilmentStatIsAStatWithNoAttribute holds the two lists alike.
		TEXT("minion_bleed_chance"),
		TEXT("minion_poison_chance"),
		TEXT("minion_disease_chance"),
		TEXT("minion_void_splinter_chance"),
		TEXT("minion_necrosis_chance"),
		TEXT("minion_burn_chance"),
		TEXT("minion_madness_chance"),
		TEXT("minion_cripple_chance"),
		TEXT("minion_cripple_magnitude"),
		TEXT("minion_weaken_chance"),
		TEXT("minion_weaken_magnitude"),
		TEXT("minion_shred_chance"),
		TEXT("minion_stun_chance"),
		// Whether a creature that dies carrying a curse this character laid
		// rises as an imp for it, read by UCataclysmRisenImps::CurserOf. A flag:
		// the Ritualist's starting node sets it to one. Issue #1479.
		TEXT("curse_death_raises_imp"),
		// Whether this character's melee swings pick their targets across a
		// full circle, read by UCataclysmStrikeSkill::ArcDegrees. A flag: Every
		// Swing Lands' second row sets it to one. Issue #1515.
		TEXT("melee_arc_full_circle"),
		// The three rows that give allies this character's damage buffs, read by
		// UCataclysmSharedBuffs::Step on the regeneration step: how far a running
		// self buff's More damage reaches, how far a Support skill's reaches, and
		// the More damage every ally within 5 m gains. Issue #1833 group E part 4a.
		TEXT("self_buff_shared_within_metres"),
		TEXT("support_buff_shared_within_metres"),
		TEXT("nearby_allies_more_damage"),
		// How many seconds an imp raised where this character's necrosis killed
		// an enemy lasts, read by UCataclysmRisenImps::RiseOnNecrosisKill, and
		// how many seconds after a summoned minion dies it is summoned again,
		// read by UCataclysmSummonSkill::ScheduleResummon. Above zero is each
		// rule being held. Issue #1833 group E part 4b.
		TEXT("necrosis_kill_raises_imp_seconds"),
		TEXT("minion_resummoned_after_seconds"),
		// Whether this character's aura gives the allies inside it the
		// immunities it gives its caster, read by
		// UCataclysmAuraSkill::ShareImmunitiesWithAlliesInside on every pulse. A
		// flag. Issue #1833 group E part 4c.
		TEXT("aura_shares_immunities_with_allies"),
		// The class points a worn row grants, read by
		// UCataclysmPassivePoints::GrantedByWornRows in
		// UCataclysmEquipmentComponent::RefreshAttributes off the worn rows
		// themselves, each row's value rounded down by itself. Ruled 2026-10-09:
		// "Gain 5-10 class points". A count. No gameplay attribute and no base,
		// and nothing asks for it through the stat pipeline.
		TEXT("class_points_granted"),
		// How far a Ritualist's minions draw nearby enemies off their summoner,
		// and how many minions that takes. Both read by
		// UCataclysmCommand::MinionDrawingEnemyFrom for the Behind the Veil
		// keystone. A reach above zero IS the keystone being present, so there is
		// no third stat holding a flag.
		TEXT("minions_draw_nearby_enemies_metres"),
		TEXT("minions_draw_nearby_enemies_minimum"),
		// Whether it is removed, read by UCataclysmSkillTemplate::ApplyManaOnHit.
		TEXT("mana_on_hit"),
		// What a skill costs, read by UCataclysmGameplayAbility::ManaCostFor,
		// which hands it the SKILL'S OWN cost as the base. Issue #1815. There is
		// nothing for an attribute to hold: every skill has a different cost, so
		// one number on the character would be the wrong number for all but one
		// of them.
		TEXT("mana_cost"),
		// How much longer a cooldown is, read by
		// UCataclysmGameplayAbility::CooldownAfterReduction. Issue #1994. It has
		// no gameplay attribute: its rows are asked with the skill's tags, the
		// route that honours a row scoped to a slot (issue #1981), and three of
		// the five sentences it serves are scoped.
		TEXT("cooldown_lengthening"),
		// How much faster a cooldown recovers, as a divisor of its own beside the
		// reduction, read by UCataclysmGameplayAbility::CooldownAfterReduction.
		// Issues #1820 and #41, for the dungeon rule Fragmented Reality. No
		// gameplay attribute and no base: its rows are asked with the skill's
		// tags, as the lengthening's are.
		TEXT("cooldown_recovery"),
		// How far a character's resistance cap moves from 70, read by
		// UCataclysmDamageCalculation::ResistanceCapOf. Issue #1833, the kill
		// counter.
		TEXT("resistance_cap"),
		// Flat uses added to a skill with a cooldown, read by
		// UCataclysmAbilitySystemComponent::SkillChargesMaximum. Issue #1833,
		// skill charges: "Ultimate has 1-3 additional charges" and five more.
		TEXT("skill_charges_bonus"),
		// What share of current health a cast pays INSTEAD of its mana, read by
		// UCataclysmGameplayAbility::ManaCostPaidAsHealthPercent. Issues #1820
		// and #41. Written by the dungeon floor rule `Famine_Desperate_Measures`
		// under the condition `mana_below`. No gameplay attribute, for the
		// reason `mana_cost` gives: it is asked per cast, with the skill's tags
		// and the character's conditions at that moment.
		TEXT("mana_cost_as_current_health_percent"),
		// What share of the mana a cast takes is also taken from health, read
		// by UCataclysmGameplayAbility::ApplyCost. 2026-10-23, G7c. Written by
		// the dungeon floor rule `Celestial_Edict_of_Abstinence`. No gameplay
		// attribute, for the reason `mana_cost` gives: it is asked per cast.
		TEXT("mana_cost_also_taken_from_health_percent"),
		// A flag: an attacker's critical strike deals no extra damage, read by
		// CataclysmVitalAttributeSet.cpp beside the critical multiplier.
		// 2026-10-23, G7c. Written by the dungeon floor rule
		// `Celestial_Edict_of_Humility`. No gameplay attribute: asked per blow.
		TEXT("critical_strikes_deal_no_extra_damage"),
		// What share a hit keeps when its critical roll fails, read by
		// CataclysmVitalAttributeSet.cpp beside the critical multiplier and
		// applied by UCataclysmDamageCalculation::Resolve. Issue #1686. No
		// gameplay attribute: it is asked per blow, with the skill's tags, and
		// its base of 100 comes from `EngineSuppliedBases`.
		TEXT("non_critical_damage"),
		// What share a projectile's landed contacts after its first keep, read
		// by ACataclysmProjectile::HitOne. Issue #1686. No gameplay attribute:
		// asked per contact with the firing skill's tags, based at 100 by
		// `EngineSuppliedBases`.
		TEXT("projectile_later_hit_damage"),
		// What share a skill's zone deals on its first sweep, read by
		// UCataclysmSkillTemplate::LeaveGroundAlong. Issue #1686. No gameplay
		// attribute: asked once per zone with the skill's tags, based at 100 by
		// `EngineSuppliedBases`.
		TEXT("zone_first_sweep_damage"),
		// Four more a persistent area reads where a skill leaves it, in
		// UCataclysmSkillTemplate::LeaveGroundAlong and LeaveTerrainAlong, each
		// with the skill's tags. Ruled 2026-10-06. The first is based at 100 by
		// `EngineSuppliedBases`; the other three have no base.
		TEXT("persistent_area_duration"),
		TEXT("zone_damage_per_enemy_inside"),
		TEXT("zone_slow_percent"),
		TEXT("only_one_persistent_area"),
		// How fast the class resource is gained, read by
		// UCataclysmAbilitySystemComponent::ClassResourceGainScaled at each
		// gain. Ruled 2026-10-07. No gameplay attribute: asked per gain with no
		// tags, based at 100 by `EngineSuppliedBases`.
		TEXT("class_resource_generation"),
		// And two flags a ground zone reads there too: a stagger for whoever
		// enters, and the ailment of the zone's own damage type each sweep.
		// Ruled 2026-10-06.
		TEXT("zone_staggers_on_entry"),
		TEXT("zone_applies_own_ailment"),
		// And two by which a row gives a zone to a skill that states no
		// ground, each a number of seconds, read by
		// UCataclysmSkillTemplate::LeaveRowZoneAt. Ruled 2026-10-06.
		TEXT("zone_at_start_and_end_seconds"),
		TEXT("zone_at_impact_seconds"),
		// And two that open fissures in a star from a skill's own ground: how
		// many, and how many metres each runs, read with the skill's tags by
		// UCataclysmSkillTemplate::LeaveGroundStarAt. Earthquake's star,
		// WAR-HAM-H-1 (2026-12-10). No gameplay attribute.
		TEXT("ground_star_fissures"),
		TEXT("ground_star_length_metres"),
		// And four a worn row states that only a Movement skill reads, with
		// its own tags: a pull where it arrived, a hit along a charge's
		// path, a random direction, and an explosion at both ends. Read by
		// UCataclysmMovementSkill::WornRowStat. Ruled 2026-10-07.
		TEXT("movement_pulls_nearby_on_arrival"),
		TEXT("movement_path_damage_percent"),
		TEXT("movement_random_direction"),
		TEXT("movement_explodes_at_both_ends"),
		// And two flags by which a zone reaches the character who left it:
		// its damage, and its effects. Read where the zone is left. The
		// owner's decision of 2026-10-06.
		TEXT("zone_damages_its_owner"),
		TEXT("zone_applies_effects_to_owner"),
		// And the percent of its owner's walking speed at which a zone
		// follows them. Read where the zone is left. Ruled 2026-10-06.
		TEXT("zone_follows_owner_percent"),
		// And a flag on a commander: a minion of theirs that is killed
		// leaves a chaos pool. Read by ACataclysmMinion::HandleDeath. Ruled
		// 2026-10-06.
		TEXT("minions_leave_chaos_pools"),
		// And two about damage over time on the character who carries
		// them. Ruled 2026-10-06. A flag that refuses an ailment, asked with
		// the ailment's tag by UCataclysmSkillEffects::ApplyDamageOverTime;
		// and a flag that puts every tick to the mana first, read by
		// UCataclysmDamageCalculation::Resolve. A third, the percent of a
		// bleed tick the energy shield took, was retired on 2026-11-26.
		TEXT("ailment_immunity"),
		TEXT("damage_over_time_taken_from_mana_first"),
		// And four read at one site each. Ruled 2026-10-07. None has a
		// gameplay attribute. The percent more an energy shield loses for
		// each point it stops, read by UCataclysmDamageCalculation::Resolve;
		// how fast a payment of leech arrives, read by
		// UCataclysmLeech::PayoutSecondsFor and based at 100 by
		// `EngineSuppliedBases`; the least width of a strike's arc, read by
		// UCataclysmStrikeSkill::ArcAtLeastDegrees with the skill's tags;
		// and the seconds a staggered enemy is rooted, read by
		// UCataclysmSkillEffects::ApplyStagger.
		TEXT("energy_shield_damage_taken"),
		TEXT("leech_payout_rate"),
		TEXT("strike_arc_at_least_degrees"),
		// How far a strike a row throws flies, in metres, read by UCataclysmStrikeSkill::ThrownReachCm with the skill's
		// tags: "Your Shield Bash throws your shield up to 8 meters" (WAR-SHD-H-1, ruled 2026-12-09). No base.
		TEXT("strike_thrown_metres"),
		// How long a strike's line is, in metres, read by UCataclysmStrikeSkill::LineReachCm with the skill's tags:
		// "Your Rending Strike is a 6 meter thrust through every enemy in its line" (WAR-SW-H-1, 2026-12-11). No base.
		TEXT("strike_line_metres"),
		// Whether a strike rolls out as a ring that travels 20 m over 1 second instead of striking its area at once,
		// read by UCataclysmStrikeSkill::RollsOutAsARing with the skill's tags: "Your Requiem rolls out as a ring that
		// travels 20 meters over 1 second, striking each enemy once as it passes" (DTH-WND-U-2, accepted 2026-12-14).
		// No base.
		TEXT("strike_rolls_out_as_a_ring"),
		// Whether a strike moves its user to the farthest enemy it struck instead of pulling what it struck, read by
		// UCataclysmStrikeSkill::PullsYouToTheFarthest with the skill's tags: "Your Soul Lash drags you to the
		// farthest enemy it struck instead of dragging them to you" (DTH-WHP-H-2, accepted 2026-12-14). No base.
		TEXT("strike_pulls_you_to_farthest"),
		// Whether a thrown strike passes through every enemy and comes back to the thrower, read by
		// UCataclysmStrikeSkill::ThrownReturns with the skill's tags: "Your Gravebell is thrown: the greatsword spins 10
		// meters out and back" (DTH-GS-H-2, accepted 2026-12-14). No base.
		TEXT("strike_thrown_returns"),
		// How far a strike's wave goes on through its arc, in metres, and the percent of the swing's figure it strikes
		// for, read by UCataclysmStrikeSkill::WaveReachCm and WaveDamagePercent with the skill's tags: "Grim Swath sends a
		// wave of grave-cold on through its arc, striking everything up to 10 meters away for 50% of the swing's damage"
		// (DTH-GAX-H-3, accepted 2026-12-14). No base.
		TEXT("strike_wave_metres"),
		TEXT("strike_wave_damage_percent"),
		// How near the user's minion must stand to deal the user's strike at its own target, in metres, read by
		// UCataclysmStrikeSkill::DealtByMinionCm with the skill's tags: "Your Mercy Stroke is dealt by your nearest minion
		// within 10 meters, at that minion's target" (DTH-SW-H-3, accepted 2026-12-14). No base.
		TEXT("strike_dealt_by_minion_metres"),
		// How far each swing of a strike carries its user toward the nearest enemy, in metres, read by
		// UCataclysmStrikeSkill::TurnCarriesYouCm with the skill's tags: "Each turn of Pyroclasm carries you 1.5 meters
		// toward the nearest enemy, so the spin travels through the pack" (DEM-GAX-U-5, accepted 2026-12-14). No base.
		TEXT("strike_turns_carry_you_metres"),
		// How far a self buff leaps its caster toward the aim before it is granted, in metres, read by
		// UCataclysmSelfBuffSkill::LeapsCmWithRows with the skill's tags: "Unbroken leaps you to a point within 8 meters
		// and plants you there" (DEM-GS-P-6, accepted 2026-12-14). No base.
		TEXT("buff_leaps_metres"),
		// How many seconds a blink takes as a flight instead of arriving at once, read by
		// UCataclysmMovementSkill::FliesForSecondsWithRows through WornRowStat with the skill's tags: "Ashwalk becomes a 1
		// second flight as ash: you are untargetable, pass through enemies and roll 100% burn chance on each one you
		// cross" (DEM-DAG-M-5, accepted 2026-12-14). No base.
		TEXT("movement_blink_flies_seconds"),
		TEXT("stagger_root_seconds"),
		// Points of maximum health reserved, read by
		// UCataclysmAbilitySystemComponent::HealthReserved, which every heal's
		// ceiling and the regeneration step's hold read. Issue #1833, health
		// reservation: "Each minion reserves 100-500 hp", scaled by the minions
		// held. No gameplay attribute: asked by name with the character's state.
		TEXT("health_reserved"),
		// The share of maximum health reserved, read by the same function.
		// Issue #1833: "80%-99% of your health is reserved". No gameplay
		// attribute, for the same reason.
		TEXT("health_reserved_percent"),
		// Increases to every duration a skill sets -- its buff, its effect, a
		// mark, a terrain -- read by UCataclysmSkillTemplate::OwnDurationMultiplier
		// with the skill's tags. Issue #1833: "Your support ability duration is
		// increased by 50%-100%".
		TEXT("skill_duration"),
		// Increases to a self-buff skill's buff alone, read by the same
		// function. Issue #1833: "Buff effects you apply last 30%-60% longer".
		TEXT("buff_duration"),
		// Increases to every debuff this character places on an enemy, read by
		// UCataclysmSkillEffects::DebuffDurationMultiplierOf in
		// ApplyTagForDuration and DamageOverTimeNumbers. Issue #1833: "Debuff
		// effects you apply last 30%-60% longer".
		TEXT("debuff_duration"),
		// Increases to the range a skill states, read by
		// UCataclysmSkillTemplate::ScaledRangeCm with the skill's tags. Issue
		// #1833: "Your ranged skills have 20%-40% increased range".
		TEXT("skill_range"),
		// Increases to a skill's projectile speed, read by
		// UCataclysmSkillTemplate::ScaledProjectileSpeed with the skill's tags.
		// Issue #1833: "Ranged skills have 30%-60% increased projectile speed".
		TEXT("projectile_speed"),
		// Two more a projectile skill reads where it fires, each with the
		// skill's tags, in UCataclysmProjectileSkill::BouncesWithRows and
		// PierceWithRows. Ruled 2026-10-07. A whole number added to the bounces
		// the skill states: "Projectiles ricochet 1-4 times". And a flag by
		// which the skill pierces all: "Spells pierce through all enemies in
		// their path". Neither has a base.
		TEXT("projectile_bounces"),
		TEXT("projectile_pierce_all"),
		// Two a piercing shot asks with its skill's tags when it is fired, in ACataclysmProjectile::Fire, for its burst
		// where it stops (`Finish`): the radius in metres, and the share of its damage in percent. "Your Siege Bolt
		// bursts where its flight ends, dealing 50% of its damage in 3 metres". No base.
		TEXT("projectile_end_burst_metres"),
		TEXT("projectile_end_burst_damage"),
		// How many enemies in all a burning enemy's burn passes to when it dies inside a Demonic aura, asked by
		// UCataclysmAuraSkill::BurnPassesOnDeathCount with the aura's tags. Conflagration's row (DEM-ALL-A-1): "its burn
		// passes to 2-3 enemies instead of 1". No base: with no row it reads nought, and the caller holds the
		// count to at least 1, the aura's own one enemy.
		TEXT("burn_passes_on_death_count"),
		// The most throws kills may add to one use of a rack, asked by
		// UCataclysmProjectileSkill::RackThrowsAddedByKillsCap with the skill's tags when the rack starts. None
		// Spared's row (DTH-XB-U-1): "Every enemy None Spared kills adds 1 bolt to the volley, up to 6-10 more". No
		// base: with no row it reads nought, and the rack ends as it always has.
		TEXT("rack_throws_added_by_kills"),
		// A flag every group of a skill's instances asks with the skill's tags where it makes its record of whom it has
		// struck, in UCataclysmSkillTemplate::CanShotgun: above nought, each instance of the group may strike the same
		// enemy. The shotgun stat, ruled 2026-12-05: "all of your projectile attacks can now shotgun". No base.
		TEXT("can_shotgun"),
		// Metres every landed blow of a skill drags its target toward the
		// point the use was aimed at, read by
		// UCataclysmSkillTemplate::PullTowardAimCm with the skill's tags in
		// LayTheLandedBlowsHolds. Death's shared enchantment mechanism "pull
		// toward a point", ruled 2026-12-04: "Death Rattle drags every enemy it
		// rattles 2 meters toward the point you cast it on". No base.
		TEXT("pull_toward_aim_metres"),
		// Increases, read by ACataclysmMinion::Spawn at the summoning, on the
		// reach and notice radius the minion's type states. Issue #1833:
		// "Gadgets have 20%-40% increased attack range".
		TEXT("minion_range"),
		// The share of armour a critical strike ignores on top of the rest,
		// asked in UCataclysmVitalAttributeSet where armour penetration is and
		// added in UCataclysmDamageCalculation::Resolve after the roll. Issue
		// #1833: "Your critical strikes ignore 20%-40% of enemy armor".
		TEXT("critical_armor_penetration"),
		// The critical strike ceiling, read over the MaxCritChance attribute in
		// UCataclysmVitalAttributeSet where a blow takes its chance. Issue
		// #1833: "Your critical strike chance cannot exceed 30%-50%".
		TEXT("max_crit_chance"),
		// The share of its maximum the energy shield may not regenerate into,
		// read in UCataclysmRegeneration::ApplyStep. Issue #1833: "Your energy
		// shield cannot recharge above 50% of its maximum".
		TEXT("energy_shield_recharge_ceiling_reduction"),
		// The share of a kill's experience granted, read by
		// ACataclysmPlayerState::ExperienceAfterGain. Issue #1833: "Kills no
		// longer generate any experience".
		TEXT("experience_gain"),
		// The share of an earning's gold paid, read by
		// ACataclysmPlayerState::GoldAfterGain. Drawbacks slice 2, 2026-12-18:
		// "You gain no gold".
		TEXT("gold_gain"),
		// The new-code drawbacks' slice 4, 2026-12-18. Three flags. "You recover health only through leech" and
		// "Healing you receive arrives over 4 seconds instead of at once", read in UCataclysmRegeneration::TopUp;
		// "Your energy shield protects your mana instead of your health", read by
		// UCataclysmRegeneration::EnergyShieldProtectsMana in the damage resolution, the skill cost and
		// UCataclysmRegeneration::LoseMana. No gameplay attribute and no base.
		TEXT("health_recovered_only_from_leech"),
		TEXT("healing_received_over_time"),
		TEXT("energy_shield_protects_mana"),
		// Increases to the experience every skill earns from a kill, read by
		// ACataclysmPlayerState::SkillExperienceGainFactor with no skill tags.
		// Issue #2803: the gem Of The Scholar, "Increases skill experience gain
		// by 10%", once gems can be socketed (#46).
		TEXT("skill_experience_gain"),
		// A share of the maximum mana added to a skill's cost, read in
		// UCataclysmGameplayAbility::ManaCostFor with the skill's tags. Issue
		// #1833: "Movement abilities cost 20%-50% of your maximum mana".
		TEXT("mana_cost_as_maximum_mana_percent"),
		// Whether what this character's retaliation strikes cannot reduce or
		// mitigate it, read by UCataclysmRetaliation::CannotBeMitigatedFor where
		// UCataclysmRetaliation::Pay builds the blow. Ruled 2026-10-12:
		// "Retaliation damage cannot be reduced or mitigated by the attacker". A
		// flag. No gameplay attribute and no base.
		TEXT("retaliation_cannot_be_mitigated"),
		// Spiteful Guard's flag, read by
		// UCataclysmAbilitySystemComponent::NoteBlockedDamageForRetaliation. The
		// War vow options' second slice, V2b, 2026-11-25. No gameplay attribute
		// and no base. (Blood Oath's `retaliation_penetration` was listed here
		// until the owner's Bulwark tree edit of 2026-12-21 removed it.)
		TEXT("blocked_damage_added_to_next_retaliation"),
		// Absorb and Return's share for a big hit, read by UCataclysmRetaliation::AmountFor while a big hit is paid
		// for; and Open Wounds' cap and decay, read by UCataclysmAbilitySystemComponent::NoteLeechHealed and
		// DecayLeechAbsorb. The War vow options' third slice, V3a, 2026-11-25. No gameplay attribute and no base.
		TEXT("retaliation_for_big_hits"),
		TEXT("leech_overheal_absorb_percent_of_maximum_health"),
		TEXT("leech_overheal_absorb_decay_percent_per_second"),
		// Colossus Eternal's save above a share of health, read by UCataclysmVitalAttributeSet at a lethal hit, and its
		// flag doubling the increases to maximum health, read by ApplyTo below. V3b, 2026-11-25. No gameplay attribute.
		TEXT("lethal_hit_survived_above_health"),
		// Unbroken's share of a hit taken from Fervour and Bloodied but Unbroken's flag, read by
		// FCataclysmWarFervour::SoakHitWithFervour and PayLethalOverflowWithFervour from UCataclysmVitalAttributeSet.
		// The owner's Bulwark tree edit, 2026-12-21. No gameplay attribute and no base.
		TEXT("hit_share_taken_from_fervour"),
		TEXT("lethal_hit_paid_from_fervour"),
		// Unbreaking's limit on what one hit may take, as a share of maximum
		// health, read by UCataclysmVitalAttributeSet before the soak above. The
		// owner's Ravager tree edit, 2026-12-21. No gameplay attribute and no base.
		TEXT("single_hit_cap_percent_of_maximum_health"),
		// And Last Resort's cap, read by UCataclysmAbilitySystemComponent::ApplyPoolAction. The same edit.
		TEXT("fervour_spent_heal_cap_percent"),
		// Three of the owner's Berserker tree edit, 2026-12-21, none with a gameplay attribute or a base: Unstoppable's
		// count, read by UCataclysmAbilitySystemComponent::GrantAttacksCountedAtFullFervour when an attack begins at a
		// full pool; Vital Strikes' flag, read by UCataclysmVitalAttributeSet where a blow takes its critical strike
		// chance; and Iron Will's share of the damage past an enemy's life, read by UCataclysmLeech::NoteHit.
		TEXT("attacks_counted_at_full_fervour"),
		TEXT("every_blow_is_critical"),
		TEXT("overkill_leeched_as_life_percent"),
		TEXT("max_health_increases_count_twice"),
		// Magnum Opus's flag, read by ACataclysmMinion::EldestGadgetCastsEverySkillFor at each skill use. V4b,
		// 2026-11-25. No gameplay attribute.
		TEXT("eldest_gadget_casts_every_skill"),
		// Creeping Mines's speed and reach, read by ACataclysmMinion::TrapCreepCmPerSecondFor and TrapCreepReachCmFor;
		// Lightning Rod's chance for each device, read by UCataclysmAbilitySystemComponent::BlowToDeviceChanceFor. V5a,
		// 2026-11-25. No gameplay attribute.
		TEXT("trap_creep_metres_per_second"),
		TEXT("trap_creep_reach_metres"),
		TEXT("blow_to_device_chance_per_device"),
		// Cat's Cradle's reach, pin and seconds between pins, read by ACataclysmMinion::DeviceWireReachCmFor,
		// DeviceWirePinSecondsFor and DeviceWireRepinSecondsFor at the player's step. V5b2, 2026-11-25. No gameplay
		// attribute.
		TEXT("device_wire_reach_metres"),
		TEXT("device_wire_pin_seconds"),
		TEXT("device_wire_repin_seconds"),
		// Walking Arsenal's reach, read by ACataclysmMinion::GadgetFollowWithinCmFor at a gadget's step. V5b3,
		// 2026-11-25. No gameplay attribute.
		TEXT("gadget_follow_within_metres"),
		// Bolted Together's reach and its "more" for each gadget, read by ACataclysmMinion::GadgetBoltReachCmFor at a
		// gadget's placing and move and by BoltedMorePercentPerGadgetFor at its firing. V5c, 2026-11-25. No gameplay
		// attribute.
		TEXT("gadget_bolt_reach_metres"),
		TEXT("bolted_more_percent_per_gadget"),
		// Ballista's fan, WAR-SPR-S-1 (2026-12-10): how many more bolts a machine's shot fires and how much less each
		// deals than the main bolt, in percent, read by ACataclysmMinion::ExtraBoltsOfAShot at each shot of a machine with
		// a bolt speed, with the machine's type tags and its placing skill's row tags. No gameplay attribute.
		TEXT("machine_extra_bolts"),
		TEXT("machine_extra_bolt_less_percent"),
		// The Bolt Turret's fan, WAR-XB-S-1 (2026-12-14): how much less every bolt of a machine's shot deals, the main
		// bolt among them, in percent, read by ACataclysmMinion::EveryBoltDamageFactor with the same tags. No gameplay
		// attribute.
		TEXT("machine_every_bolt_less_percent"),
		// How many seconds after this character's first hit on an enemy that
		// enemy becomes immune to this character's damage, read by
		// UCataclysmAbilitySystemComponent::IsImmuneToDamageOf where a blow on
		// that enemy is resolved. Ruled 2026-10-12: "Enemies that have been
		// alive for more than 15 seconds become immune to your damage until you
		// disengage for 3 seconds". The 15, flat; nought is no such rule. No
		// gameplay attribute and no base.
		TEXT("enemies_immune_to_you_after_seconds"),
		// How many projectiles are added to the one a projectile skill fires,
		// read by UCataclysmProjectileSkill::ExtraProjectilesWithRows where the
		// skill fires, with the skill's tags. Ruled 2026-10-12: "Skills get +1-4
		// to projectile count". AND THE BOLTS ADDED TO EACH SHOT OF A BALLISTA OR A
		// BOLT TURRET, read by ACataclysmMinion::ExtraBoltsOfAShot (issue #3267). A
		// whole number, rounded where it is read. No gameplay attribute and no base.
		TEXT("projectile_count"),
		// How many projectiles each projectile of a skill splits into at the
		// first enemy it does not pass through, read by
		// UCataclysmProjectileSkill::SplitsWithRows where the skill fires, with
		// the skill's tags. Skirmish's skill enchantment, WAR-SW-S-7, ruled
		// 2026-12-09: "splits on its first hit into 2-3 swords". A whole number,
		// rounded where it is read. No gameplay attribute and no base.
		TEXT("projectile_split_count"),
		// And how many shards a projectile splinters into where it ends, and the percent of its damage each deals: "Your
		// Marrow Lance splinters where it ends into 5 shards in a fan, each dealing 40% of its damage" (DTH-STF-H-3,
		// accepted 2026-12-14). Read by UCataclysmProjectileSkill::SplintersWithRows and SplinterDamageWithRows, with the
		// skill's tags. No attribute; the damage share's base of 100 is supplied at the read.
		TEXT("projectile_splinters_at_end"),
		TEXT("projectile_splinter_damage"),
		// And how many times a shot's break bounces on to break again, and how far each bounce goes: "Nightshade's vial
		// bounces on from where it breaks 2-3 times, 4 meters each toward the nearest enemy, breaking again each time"
		// (DTH-FST-S-2, accepted 2026-12-14). Read by UCataclysmProjectileSkill::BreakBouncesWithRows and
		// BreakBounceCmWithRows, with the skill's tags. No attribute and no base.
		TEXT("projectile_break_bounces"),
		TEXT("projectile_break_bounce_metres"),
		// And whether a weapon a skill buries returns to its thrower when nobody is in reach, to be buried by the
		// thrower's next landed blow: "With no enemy in reach, your Hungering Soul returns to you and lodges in the next
		// enemy you hit" (DTH-WND-H-4, accepted 2026-12-14). Read by UCataclysmProjectileSkill::SoulReturnsWithRows, with
		// the skill's tags. No attribute and no base.
		TEXT("projectile_soul_returns"),
		// And whether none of a character's hits can be evaded, melee or not: "Your hits cannot be evaded", the
		// enchantment for weapons and gloves ruled 2026-12-16. Read by UCataclysmVitalAttributeSet where the incoming
		// hit is assembled, on the hit's instigator, with the hit's tags. No attribute and no base.
		TEXT("hit_evasion_suppressed"),
		// The split of a weapon a skill buries in what it strikes, read by
		// UCataclysmProjectileSkill::SplitHostsWithRows and its two siblings
		// where the throw buries it, with the skill's tags, each as the largest
		// of its rows rather than their sum. The Harrower's skill enchantment,
		// DEM-AXE-S-1, and Hungering Soul's, DTH-WND-H-1, ruled 2026-12-10: when
		// its host dies the weapon goes into the 2 nearest enemies, each split
		// dealing 40% less, up to 4 souls at once. No gameplay attribute and no
		// base.
		TEXT("buried_weapon_split_hosts"),
		TEXT("buried_weapon_split_less_percent"),
		TEXT("buried_weapon_most_at_once"),
		// How far, in metres, each projectile of a skill looks for a cursed
		// enemy ahead of it to turn toward, read by
		// UCataclysmProjectileSkill::SeeksCursedWithRowsCm where the skill fires,
		// with the skill's tags. Malefice's skill enchantment, DEM-WND-H-6,
		// ruled 2026-12-09: "it turns toward the nearest cursed enemy ahead of it
		// within 20 meters that it can still reach". No gameplay attribute and
		// no base.
		TEXT("projectile_seeks_cursed_metres"),
		// The share of its figure, as a percent, each returning projectile of a
		// skill strikes for on its way back, read by
		// UCataclysmProjectileSkill::ReturnDamagePercentWithRows where the skill
		// fires, with the skill's tags. Thrown Axe's skill enchantment,
		// WAR-AXE-S-1, ruled 2026-12-12: "hitting every enemy on the way back for
		// 50% damage". No gameplay attribute and no base.
		TEXT("projectile_return_damage_percent"),
		// The more damage, as a percent, each contact of a projectile deals for
		// every enemy it has already landed on, at most five counted, read by
		// UCataclysmProjectileSkill::MoreDamagePerEnemyPiercedWithRows where the
		// skill fires, with the skill's tags. Skewer's skill enchantment,
		// DEM-SPR-S-1, ruled 2026-12-14: "Skewer deals 15%-25% more damage to each
		// enemy for every enemy it has already run through". No gameplay
		// attribute and no base.
		TEXT("projectile_more_damage_per_enemy_pierced"),
		// Whether a skill's straight shots end at the point aimed at, no nearer
		// than 2 metres, rather than a whole range out, read by
		// UCataclysmProjectileSkill::LandsAtAimWithRows with the skill's tags.
		// Spinning Axe's skill enchantment, WAR-GAX-S-5, ruled 2026-12-14: "Your
		// Spinning Axe turns back at your cursor instead of at the end of its 12
		// metre range". No gameplay attribute and no base.
		TEXT("projectile_lands_at_aim"),
		// The seconds after which a skill's shot, fired straight up, comes down
		// where its caster stood at the press, read by
		// UCataclysmProjectileSkill::LandsWhereCastAfterSecondsWithRows with the
		// skill's tags. Artillery Strike's skill enchantment, WAR-2HXB-U-5, ruled
		// 2026-12-14: "fired straight up and comes down 1.5 seconds later where
		// you stood when you fired it". No gameplay attribute and no base.
		TEXT("projectile_lands_where_cast_after_seconds"),
		// Whether a thrown weapon that embeds stays in the character's hand,
		// read by UCataclysmProjectileSkill::ThrowDoesNotDisarmWithRows with the
		// skill's tags. Sundering Throw's skill enchantment, WAR-GS-S-3, ruled
		// 2026-12-14: "Your Sundering Throw no longer disarms you". No gameplay
		// attribute and no base.
		TEXT("throw_does_not_disarm"),
		// Whether a cast that holds its caster through its delay frees the
		// caster instead, read by UCataclysmSkillTemplate::CastDelayHoldsItsCaster
		// with the skill's tags. Worldbreaker's skill enchantment, WAR-HAM-U-3,
		// ruled 2026-12-14: "Your Worldbreaker no longer holds you". No gameplay
		// attribute and no base.
		TEXT("cast_delay_does_not_hold"),
		// How fast, in metres a second, a scattered rack's marked point follows
		// the aim between throws, read by UCataclysmProjectileSkill::
		// RackFollowsAimCmPerSecondWithRows with the skill's tags. Artillery
		// Barrage's skill enchantment, WAR-XB-U-1, approved 2026-12-14. No
		// gameplay attribute and no base.
		TEXT("projectile_rack_follows_aim_metres_per_second"),
		// The share, in percent, a scattered rack's throw strikes for a second
		// time 0.5 seconds later, in place of the mine it would lay, read by
		// UCataclysmProjectileSkill::RackBurstsTwicePercentWithRows with the
		// skill's tags. Artillery Barrage's skill enchantment, WAR-XB-U-3,
		// approved 2026-12-14. No gameplay attribute and no base.
		TEXT("projectile_rack_bursts_twice_percent"),
		// How many degrees from straight away a knockback may turn toward the
		// aim, read by UCataclysmSkillTemplate::KnockbackTowardAimDirection
		// with the skill's tags. Haymaker's skill enchantment, WAR-FST-H-4,
		// approved 2026-12-14. No gameplay attribute and no base.
		TEXT("strike_knockback_toward_aim_degrees"),
		// How far, in metres, a strike's centre may be driven toward the aim,
		// fixed at the press, read by UCataclysmStrikeSkill::CastAtAimCm with
		// the skill's tags. Warlord's Decree's skill enchantment, WAR-GS-U-3,
		// approved 2026-12-14. No gameplay attribute and no base.
		TEXT("strike_cast_at_aim_metres"),
		// How far, in metres, from its caster a self buff's ring of traps may
		// be centred on the enemy nearest the aim, read by
		// UCataclysmSelfBuffSkill::RingOnAimedEnemyCmWithRows with the skill's
		// tags. Death by a Thousand Cuts' skill enchantment, WAR-DAG-U-7,
		// approved 2026-12-14. No gameplay attribute and no base.
		TEXT("buff_ring_on_aimed_enemy_metres"),
		// How far, in metres, and how wide, in degrees, the cone toward the
		// aim a self buff's taunt searches instead of its round radius, read
		// by UCataclysmSelfBuffSkill::TauntConeCm and TauntConeDegrees with the
		// skill's tags. Warcry's skill enchantment, WAR-HAM-P-2, accepted
		// 2026-12-12: "carries 20 meters in a 60 degree cone toward your aim,
		// instead of 10 meters all round". No gameplay attribute and no base.
		TEXT("taunt_cone_metres"),
		TEXT("taunt_cone_degrees"),
		// Whether each projectile of a skill strikes only the farthest enemy in
		// its range toward the aim, read by
		// UCataclysmProjectileSkill::HooksFurthestWithRows where the skill
		// fires, with the skill's tags. Gallows Chain's skill enchantment,
		// DTH-WHP-S-7, accepted 2026-12-12. No gameplay attribute and no base.
		TEXT("projectile_hooks_furthest"),
		// Whether each projectile of a skill glances back and forth between the
		// first two enemies it strikes, read by
		// UCataclysmProjectileSkill::GlancesBetweenFirstTwoWithRows where the
		// skill fires, with the skill's tags. Carom's skill enchantment,
		// DEM-AXE-H-3, accepted 2026-12-12. No gameplay attribute and no base.
		TEXT("projectile_glances_between_first_two"),
		// Whether a projectile skill's shot carries its caster with it on its way out and does not come back, read by
		// UCataclysmProjectileSkill::CarriesYouWithRows where the skill fires, with the skill's tags: "Emberhurl carries
		// you with the greataxe: you travel its 12 meters with it through the line and land where it turns, and it does
		// not come back" (DEM-GAX-S-1, accepted 2026-12-14). No gameplay attribute and no base.
		TEXT("projectile_carries_you"),
		// How far away an aura can be set on an enemy instead of its caster, in metres, read by
		// UCataclysmAuraSkill::SetOnEnemyWithinCm as the aura goes up, with the skill's tags: "Living Pyre can be set on
		// an enemy within 8 meters instead of you" (DEM-FST-U-4, accepted 2026-12-14). No gameplay attribute and no base.
		TEXT("aura_set_on_enemy_within_metres"),
		// Demonic's second delivery batch, approved by the coordinating session 2026-12-18. Each is asked with the
		// skill's tags and has no gameplay attribute and no base.
		// Whether pulling a planted greatsword free also strikes every enemy on the line back to the hand, read by
		// UCataclysmStrikeSkill::RecallStrikesTheLineWithRows as the weapon is pulled free (DEM-GS-S-2).
		TEXT("planted_weapon_recall_strikes_the_line"),
		// Whether a one-move charge thrown at an aimed enemy hauls it in and leaves its user in place, read by
		// UCataclysmMovementSkill::EnemyToHaulIn as the move begins (DEM-WHP-M-1).
		TEXT("movement_hauls_the_enemy_in"),
		// Whether a projectile skill is cast from the commanded creature nearest the aim, read by
		// UCataclysmProjectileSkill::CommandedToCastThrough as the skill is pressed (DEM-STF-H-6).
		TEXT("projectile_cast_through_commanded"),
		// How long a strike's round terrain runs as a line the way its caster faces, in metres, read by
		// UCataclysmStrikeSkill::ThicketLineCm as the terrain is laid (DEM-SPR-U-5).
		TEXT("terrain_thicket_line_metres"),
		// How long a strike's burning ground runs forward as a line, in metres, read by
		// UCataclysmStrikeSkill::GroundForwardLineCm as the ground is laid (DEM-GAX-H-1).
		TEXT("ground_forward_line_metres"),
		// How far beyond a swing's reach a blade may be thrown at the nearest enemy, in metres, read by
		// UCataclysmStrikeSkill::ThrowsBeyondReachCm at each swing, with the skill's tags: "Each strike of your Bladestorm
		// also throws a blade at the nearest enemy beyond its reach, within 10 meters" (WAR-SW-U-1, accepted 2026-12-18).
		// No gameplay attribute and no base.
		TEXT("strike_throws_beyond_reach_metres"),
		// How near another enemy must stand to a cursed one to be tied to it, in metres, read by
		// UCataclysmDebuffSkill::TiesToNearestCm as the curse lands, with the skill's tags: "Your Entangle ties its target
		// to the nearest other enemy within 6 meters; both share its Cripple and damage taken" (WAR-WHP-P-3, accepted
		// 2026-12-18). No gameplay attribute and no base.
		TEXT("debuff_ties_to_nearest_metres"),
		// THE DEATH DELIVERY BATCH 3, accepted by the coordinating session 2026-12-19, each read with the skill's tags and
		// none with a gameplay attribute or a base:
		// - the radius round a curse's first enemy it takes the rest from, at least, in metres, read by
		//   UCataclysmDebuffSkill::SignedOnWithinCm: "Your Death Warrant is signed on every enemy within 4 meters of its
		//   target, up to 4" (DTH-SW-S-2, with shape_max_targets 3);
		TEXT("debuff_signed_on_within_metres"),
		// - how near an enemy must stand for a self buff to be set on it instead of its caster, in metres, read by
		//   UCataclysmSelfBuffSkill::SetOnEnemyCmWithRows: "Hemlock can be flicked onto an enemy within 8 meters instead"
		//   (DTH-FST-P-3);
		TEXT("buff_set_on_enemy_within_metres"),
		// - how far a self buff's blows throw what they hit instead of dragging it, in metres, and the per cent of weapon
		//   damage a throw stopped short by something solid strikes, read by
		//   UCataclysmSelfBuffSkill::ThrowsInsteadOfDragCmWithRows and ThrownIntoWallPercentWithRows: "your blows throw
		//   what they hit 1 meter away instead ... and an enemy thrown into a wall or obstacle takes 100% weapon damage"
		//   (DTH-WHP-P-6);
		TEXT("blows_throw_instead_of_drag_metres"),
		TEXT("thrown_into_wall_damage_percent"),
		// - above nought, a summon's minions are let out by its caster's hits instead of on its timer, read by
		//   UCataclysmSummonSkill::ReleasedByYourHitsWithRows: "each of your hits lets a wisp out at the enemy struck, up
		//   to 8" (DTH-STF-S-6);
		TEXT("summon_released_by_your_hits"),
		// - above nought, a timed aura is one call, read by UCataclysmAuraSkill::BecomesOneCallWithRows: "Your Grave
		//   Muster becomes one call" (DTH-GS-P-6).
		TEXT("aura_becomes_one_call"),
		// THE DEATH DELIVERY BATCH 4, accepted by the coordinating session 2026-12-19, each read with the skill's tags and
		// none with a gameplay attribute or a base:
		// - above nought, each arrival of a circling flicker puts one of the caster's minions beside the enemy it struck,
		//   read by UCataclysmMovementSkill::ArrivalBringsAMinion: "Your minions dance with you: at each arrival one of
		//   your minions appears beside the enemy you struck" (DTH-SW-U-4);
		TEXT("movement_arrival_brings_a_minion"),
		// - how far from where they rose a summon's minions look for the farthest enemy to charge, in metres, read by
		//   UCataclysmSummonSkill::ChargesFarthestWithinCm: "Your Barrow Guards charge the farthest enemy within 12 meters
		//   as they rise, with 100% Cripple chance against everything in their path" (DTH-GS-U-4);
		TEXT("summon_charges_farthest_within_metres"),
		// - above nought, a summon's minions pass through enemies, striking each they pass, read by
		//   UCataclysmSummonSkill::PassesThroughEnemiesWithRows: "Shades of your Wailing Host pass through enemies,
		//   striking each one they pass, instead of stopping at one" (DTH-GS-S-5).
		TEXT("summon_passes_through_enemies"),
		// THE DEATH DELIVERY BATCH 5, accepted by the coordinating session 2026-12-19, each read with the skill's tags and
		// neither with a gameplay attribute or a base:
		// - the seconds over which a strike takes the enemies it caught one at a time, nearest first, read by
		//   UCataclysmStrikeSkill::HaulsOneAtATimeSeconds: "Your Last Toll drags the enemies it catches one at a time,
		//   nearest first, over 2 seconds, striking each for 350% as it reaches your feet" (DTH-WHP-U-4);
		TEXT("strike_hauls_one_at_a_time_seconds"),
		// - above nought, a wound's burst opens the same wound on every enemy it strikes, read by
		//   UCataclysmWoundBurst::OpensTheWound: "Gravetouch's burst opens the same wound on every enemy it hits, so one
		//   burst can set off the next" (DTH-FST-H-1).
		TEXT("burst_opens_the_wound"),
		// How long an enemy is pinned when a summoned minion rises at its feet, in seconds, read by
		// UCataclysmSummonSkill::RisesAtEnemiesPinSeconds as the use raises, with the skill's tags: "Shallow Graves' husks
		// rise at the feet of the 4 enemies nearest the point, holding each in place for 1 second" (DTH-GAX-S-3, accepted
		// 2026-12-18). No gameplay attribute and no base.
		TEXT("summon_rises_at_enemies_pin_seconds"),
		// How far a walked charge rebounds off a wall, in metres, read by UCataclysmMovementSkill::ReboundsCm through
		// WornRowStat with the skill's tags: "When your Bull Rush hits a wall, you rebound and charge 5 metres back in the
		// reflected direction" (WAR-FST-M-3, accepted 2026-12-18). No gameplay attribute and no base.
		TEXT("charge_rebounds_metres"),
		// The percent of the summoner's weapon damage a placed machine's bolt deals, read by
		// ACataclysmMinion::ShootsWeaponPercent at each attack its brain chooses, with the machine's type tags and its
		// placing skill's row tags: "Your Effigy looses a bolt at the nearest enemy within 14 meters every second for
		// 40%-60% weapon damage" (DTH-XB-S-2, accepted 2026-12-18). No gameplay attribute and no base.
		TEXT("deployable_shoots_weapon_percent"),
		// How far a landed leap may leap on to the next enemy, in metres, and how many more times, read by
		// UCataclysmMovementSkill::LeapChainReachCm and LeapChainLeaps through WornRowStat with the skill's tags after
		// the landing: "After landing, your Savage Leap leaps again to the nearest enemy within 8 metres, up to 2 more
		// times, each slam dealing 30% less damage" (WAR-GAX-M-1, accepted 2026-12-19). And how a charge that arrives once
		// carries on: "Flashpoint carries on through enemies to the next burning enemy within 8 meters, 2-3 more times,
		// bursting at each" (DEM-SW-M-1, accepted 2026-12-21). No gameplay attribute and no base.
		TEXT("movement_leap_chain_reach_metres"),
		TEXT("movement_leap_chain_leaps"),
		// Whether an aura stands around its caster's nearest permanent minion instead of the caster, read by
		// UCataclysmAuraSkill::StandsAroundAPermanentMinion with the skill's tags as the ring chooses its centre: "Your
		// Pall of Ending stands around your nearest permanent minion instead of you, and is 30%-50% wider" (DTH-ALL-A-4,
		// accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("aura_stands_around_permanent_minion"),
		// Hive Mind's "each one replicates your auras" (the owner's Ritualist tree edit of 2026-12-20), read by
		// UCataclysmAuraSkill::ReplicatedOnMinions with the aura's tags at each pulse. No gameplay attribute.
		TEXT("minions_replicate_your_auras"),
		// How much the line joining a summon's minions Cripples, in percent, read by
		// UCataclysmSummonSkill::JoinedByALineCripplePercent with the skill's tags as the use raises: "Your Bone Choir
		// calls one mage at your feet and one where you aim, joined by a line of grave-cold that Cripples every enemy
		// crossing it 40% for 2 seconds" (DTH-STF-U-4, accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("summon_joined_by_a_line_cripple_percent"),
		// What share of a knocked-back enemy's shoving hit each enemy it is thrown into takes, in percent, read by
		// UCataclysmSkillTemplate::ThrowsIntoOthersPercent after a landed blow's knockback, with the skill's tags:
		// "Enemies Molten Crush knocks back are thrown into one another: each one they land on takes 50% of the hit and is
		// knocked back as well" (DEM-HAM-H-1, accepted 2026-12-18). No gameplay attribute and no base.
		TEXT("knockback_throws_into_others_percent"),
		// How long a kill's burning cut lasts, in seconds, read by UCataclysmSelfBuffSkill::CutLastsSecondsWithRows at each
		// kill during the buff, with the skill's tags: "During your Butcher's Heat, kills no longer add time by themselves:
		// each drops a burning cut, and walking over one within 5 seconds adds 2 seconds and 1% more" (DEM-AXE-P-6,
		// accepted 2026-12-18). No gameplay attribute and no base.
		TEXT("kill_drops_a_cut_seconds"),
		// Whether a strike scaled by the fires it consumed puts them all into one enemy, read by
		// UCataclysmSkillTemplate::PutsConsumedIntoOneEnemy as the use strikes, with the skill's tags: "Extinction puts
		// every fire out into one enemy: the burning enemy with the most health takes the hit of every burn consumed, and
		// the others take none" (DEM-SW-U-5, accepted 2026-12-18). No gameplay attribute and no base.
		TEXT("consumed_into_one_enemy"),
		// How near the caster an enemy projectile is caught, in metres, read by
		// UCataclysmSelfBuffSkill::CatchesProjectilesCmWithRows while the buff runs, with the skill's tags: "While Coil of
		// Embers lasts, an enemy projectile that comes within 3 meters of you is caught in the coils and thrown back at the
		// nearest enemy within 15 meters for 40% weapon damage" (DEM-WHP-P-6, accepted 2026-12-18). No gameplay
		// attribute and no base.
		TEXT("buff_catches_projectiles_metres"),
		// Whether marking a quarry brings the caster's creatures to it, read by
		// UCataclysmDebuffSkill::BringsCommandedWithRows as the use lays its marks, with the skill's tags: "Marking a
		// quarry brings every creature you command to its side at once" (DEM-STF-P-1, accepted 2026-12-18). No gameplay
		// attribute and no base.
		TEXT("quarry_brings_commanded"),
		// How many bowls a slam opens in a line ahead, read by UCataclysmStrikeSkill::BowlsInALineWithRows as the swing
		// connects, with the skill's tags: "Break the World opens three 6 meter bowls one after another in a line ahead
		// of you" (DEM-HAM-U-4, accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("slam_opens_bowls_in_a_line"),
		// What share of the skill's figure each eruption of an impact deals, read by
		// UCataclysmProjectileSkill::EruptsAgainPercentWithRows where a shot leaves its ground, with the skill's tags:
		// "Blood Pyre leaves no pyre: its impact erupts 3 more times, once a second, for 50% of the impact damage each"
		// (DEM-FST-S-5, accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("impact_erupts_again_percent"),
		// How long a blink's decoy stands, in seconds, read by UCataclysmMovementSkill::DecoySecondsWithRows after the
		// move, with the skill's tags: "Foul Wake leaves a burning after-image at your start that every enemy within 8
		// meters attacks for 3 seconds, then it bursts for 80% weapon damage" (DEM-WND-M-1, accepted 2026-12-19). No
		// gameplay attribute and no base.
		TEXT("blink_leaves_a_decoy_seconds"),
		// What share of the gathered figure a held swing cuts a melee attacker for, read by
		// UCataclysmStrikeSkill::CutsMeleeAttackersPercentWithRows at each blow taken while holding, with the skill's
		// tags: "While you hold Backswing, each enemy that strikes you in melee is cut at once for 30% of the damage
		// gathered so far, and the hold goes on" (DEM-GS-H-5, accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("hold_cuts_melee_attackers_percent"),
		// How far a store's spend reaches the nearest other enemy, in metres, read by
		// UCataclysmSelfBuffSkill::SpendStrikesNearestOtherCmWithRows at each spend, with the skill's tags: "Each hit that
		// spends Martyr's Ember's store also strikes the nearest other enemy within 4 meters for the same amount"
		// (DEM-FST-P-3, accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("store_spend_strikes_nearest_other_metres"),
		// How long a consume burst's cone is, in metres, read by UCataclysmSkillTemplate::ConsumeSpreadConeCmWithRows
		// through BurstIsACone and EnemiesTheConeReaches, with the skill's tags: "Touch Off's bursts are thrown away from
		// you: each one fires a 6 meter cone pointing away from you instead of a 3 meter circle" (DEM-SW-S-6, accepted
		// 2026-12-19). No gameplay attribute and no base.
		TEXT("consume_spread_cone_metres"),
		// How far a stab from behind moves its user to the next enemy, in metres, read by
		// UCataclysmStrikeSkill::MovesBehindNextCmWithRows after each swing, with the skill's tags: "An Emberpierce from
		// behind moves you behind the nearest other enemy you can see within 6 meters" (DEM-DAG-H-2, accepted
		// 2026-12-19). No gameplay attribute and no base.
		TEXT("rear_hit_moves_behind_next_metres"),
		// Whether a flicker's arrivals go to the enemy nearest the aim, read by
		// UCataclysmMovementSkill::ArrivesNearestAimWithRows at each arrival, with the skill's tags: "Everywhere at Once
		// goes where you point: each arrival is at the enemy nearest your cursor, not the next one in turn" (DEM-DAG-U-1,
		// accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("flicker_arrives_nearest_aim"),
		// Whether a self buff is held as an aura, read by UCataclysmSelfBuffSkill::HeldAsAuraWithRows at its cost, its
		// cooldown, its activation and its reservation, with the skill's tags: "Burning Wrath becomes an aura you hold: no
		// duration and no cooldown, reserving mana while it is on" (DEM-GAX-P-5, accepted 2026-12-19). No gameplay
		// attribute and no base.
		TEXT("buff_held_as_aura"),
		// How long a thrall's old pack leaves it alone, in seconds, read by
		// UCataclysmSummonSkill::IgnoredByOldPackSecondsWithRows at the take, with the skill's tags: "For 8 seconds after
		// Subjugate takes it, a thrall is still counted one of its old pack: they do not attack it while it strikes them"
		// (DEM-STF-U-5, accepted 2026-12-19). No gameplay attribute and no base.
		TEXT("thrall_ignored_by_old_pack_seconds"),
		// Whether a thrown strike's weapon is dropped beside the enemy it struck,
		// leaving the player unarmed until they walk over it, read by
		// UCataclysmStrikeSkill::ThrownDropsTheWeapon with the skill's tags.
		// Cleaving Blow's skill enchantment, WAR-AXE-H-7, accepted 2026-12-13:
		// "drops beside it; until you walk over it you fight unarmed". No
		// gameplay attribute and no base.
		TEXT("strike_thrown_drops_the_weapon"),
		// Whether a movement skill sends its rush ahead as a wave instead of
		// moving the player, read by UCataclysmMovementSkill::SendsAWave with
		// the skill's tags. Cinder Rush's skill enchantment, DEM-FST-M-4,
		// accepted 2026-12-13: "no longer moves you: you stand and send the rush
		// ahead as a 10 meter wave of fire". No gameplay attribute and no base.
		TEXT("movement_sends_a_wave"),
		// How far from the last enemy struck a flicker chain's next enemy may
		// stand, in metres, and how many enemies the chain strikes, read by
		// UCataclysmMovementSkill::ChainReachCm and ChainSteps with the skill's
		// tags. Veilstep's skill enchantment, DTH-DAG-M-6, accepted 2026-12-13:
		// "strikes 3-4 enemies within 6 meters of each other in turn". No
		// gameplay attribute and no base.
		TEXT("flicker_chain_reach_metres"),
		TEXT("flicker_chain_steps"),
		// Whether a leap ploughs along the ground through enemies instead of
		// leaping, striking every enemy on its path, read by
		// UCataclysmMovementSkill::Ploughs with the skill's tags. Shockwave
		// Leap's skill enchantment, WAR-HAM-M-4, accepted 2026-12-13: "ploughs
		// along the ground instead of leaping". No gameplay attribute and no
		// base.
		TEXT("movement_ploughs"),
		// How far Pale Vault's fissure runs on from where it landed, in metres,
		// read by UCataclysmMovementSkill::FissureCm with the skill's tags
		// (DTH-SPR-M-5, 2026-12-19). No gameplay attribute and no base.
		TEXT("movement_fissure_metres"),
		// War delivery batch 3, 2026-12-19, each read with the skill's tags and none a gameplay attribute or with a base.
		// How many traps a blink leaves beside the enemies it passed, read by
		// UCataclysmMovementSkill::TrapsBesidePassedEnemies once the move is made: "Your Vanishing Trap leaves a blade trap
		// beside every enemy you passed, up to 4, not only at your start" (WAR-DAG-M-6).
		TEXT("movement_traps_beside_passed_enemies"),
		// Whether a second press of a placing skill recalls its gadgets, read by
		// UCataclysmDeployableSkill::PressAgainRecalls as the use places and as the key is pressed again: "Pressing Iron
		// Fortress again while it stands picks up its ballistas and sets them down where you stand, at full health; its
		// traps stay where they are" (WAR-SPR-U-6, reworded 2026-12-19).
		TEXT("deployable_press_again_recalls"),
		// The percent of weapon damage a second press of a running buff strikes for, for each second it had left, read by
		// UCataclysmSelfBuffSkill::PressAgainBlowPercentPerSecond as the key is pressed again: "Battle Rage can be used
		// again while it runs: doing so ends it with one axe blow on the nearest enemy within 4 metres, dealing 25% weapon
		// damage for each second the rage had left" (WAR-AXE-P-6).
		TEXT("buff_press_again_blow_percent_per_second"),
		// How far a spin's final hit reaches the enemies the spin struck, in metres, read by
		// UCataclysmStrikeSkill::FinalHitReachesStruckCm as the spin swings: "Your Annihilator's final hit lands on every
		// enemy the spin struck, wherever it is within 10 metres, not only those still beside you" (WAR-GAX-U-5).
		TEXT("strike_final_hit_reaches_struck_metres"),
		// How far a shot's ground travels away from the user over its life, in metres, read by
		// UCataclysmProjectileSkill::GroundSweepsForwardCm as the ground is left: "Your Suppressing Fire sweeps forward 8
		// metres over its 4 seconds" (WAR-XB-P-4).
		TEXT("ground_sweeps_forward_metres"),
		// How far a strike recalls its own weapon's thrown axe from, in metres, read by
		// UCataclysmStrikeSkill::RecallsTheThrownAxeCm at the press: "Using Sundering Arc while your Spinning Axe is in
		// flight pulls the axe back into your hands at once, and the arc reaches as far as the axe was from you, up to 12
		// metres" (WAR-GAX-H-1).
		TEXT("strike_recalls_the_thrown_axe_metres"),
		// How many hits a buff's store of blocked damage is paid over, read by
		// UCataclysmSelfBuffSkill::StoreSpreadOverHits as a block fills it: "Your Braced Guard's store is spread over your
		// next 3 non-spell hits, a third on each, instead of riding one" (WAR-SHD-P-2).
		TEXT("buff_store_spread_over_hits"),
		// How far the shockwave reaches that a buff releases each time it turns a stagger into its bonus, in metres, read
		// by UCataclysmSelfBuffSkill::StaggerShockwaveCm: "While Iron Skin runs, each time it turns a stagger into its
		// bonus damage, it also releases a 4 metre shockwave that staggers enemies for 1 second" (WAR-FST-P-1).
		TEXT("buff_stagger_shockwave_metres"),
		// Whether a buff lasts until its caster moves, read by UCataclysmSelfBuffSkill::LastsUntilYouMove at the press:
		// "Fortify no longer has a duration and no longer stops you moving: it lasts until you move or are moved, by any
		// means, and its cooldown starts when it ends" (WAR-2HXB-P-4).
		TEXT("buff_lasts_until_you_move"),
		// Whether a spinning strike is left where it was cast while its user acts freely, read by
		// UCataclysmStrikeSkill::SpinIsLeftWhereCast at the press: "Your Whirlwind of Steel is left as a 7 meter storm where
		// you cast it for 4 seconds, and you act freely meanwhile" (WAR-WHP-U-6).
		TEXT("strike_spin_left_where_cast"),
		// How far from the struck enemy a melee hit chains, in metres, while a buff runs, read by
		// UCataclysmSelfBuffSkill::MeleeHitsChainCmWithRows: "During Unchained Fury every punch also hits the nearest
		// other enemy within 4 metres for 50% damage" (WAR-FST-U-1).
		TEXT("buff_melee_hits_chain_metres"),
		// How far a buff planted as a banner reaches, in metres, read by UCataclysmSelfBuffSkill::BannerReachCmWithRows
		// at the press: "Your War Shout plants your greatsword's banner where you shout for its 10 seconds: you and your
		// allies (minions) within 6 meters of the banner get the full bonus, and nobody gets it anywhere else"
		// (WAR-GS-P-2).
		TEXT("buff_planted_as_banner_metres"),
		// The percent of weapon damage an aura strikes its most armoured enemy for every 2 seconds, read by
		// UCataclysmAuraSkill::StrikesMostArmouredPercentWithRows: "Every 2 seconds Blood and Iron strikes the enemy
		// inside it with the most armour for 40% weapon damage with 100% bleed chance" (WAR-ALL-A-2).
		TEXT("aura_strikes_most_armoured_percent"),
		// How long a wall bent into a half ring is along its bend, in metres, read by
		// UCataclysmSkillTemplate::WallHalfRingLengthCm: "Your Shield Wall is 8 meters long and bends around you in a
		// half circle" (WAR-SHD-S-3).
		TEXT("wall_bends_into_half_ring_metres"),
		// For how many seconds after a movement skill ends every hit counts as from behind, while a buff runs, read by
		// UCataclysmSelfBuffSkill::RearHitsAfterMovingSeconds: "While Slipstream lasts, every hit you land in the 1 second
		// after a movement skill counts as from behind" (DEM-DAG-P-2).
		TEXT("buff_rear_hits_after_moving_seconds"),
		// Whether the ground a trade leaves goes with the creature traded with, read by
		// UCataclysmMovementSkill::SwapGroundFollowsPartner: "Vesselstep's burning ground follows the creature you traded
		// with for its 4 seconds" (DEM-STF-M-6).
		TEXT("swap_ground_follows_partner"),
		// How far away, in metres, a strike may gather what it catches at the aimed point, read by
		// UCataclysmSkillTemplate::GathersAtAimWithinCm: "The Gathering gathers the heap at the aimed point up to 12
		// meters away instead of at your feet" (DEM-WHP-U-2).
		TEXT("gathers_at_aim_within_metres"),
		// How many more enemies a curse passes to while it lasts, read by UCataclysmDebuffSkill::PassesToMoreEnemies at
		// the use: "Madness spreads: every 2 seconds it passes from a mad enemy to one more enemy within 4 meters, up to
		// 3" (DEM-WND-S-1).
		TEXT("debuff_passes_to_more_enemies"),
		// Within how many metres of the caster a buff's cast has the caster's gadgets fire a volley, read by
		// UCataclysmSelfBuffSkill::GadgetsVolleyCm: "Your Phalanx Stance makes every gadget within 10 meters fire at every
		// enemy in its range at once" (WAR-SPR-P-1).
		TEXT("buff_gadgets_volley_metres"),
		// How many metres each enemy a walked charge kills adds to it, read by UCataclysmMovementSkill::ExtendsPerKillCm:
		// "Each enemy your Pale Rider kills adds 2 meters to the charge, up to 28 meters" (DTH-SPR-U-2).
		TEXT("charge_extends_per_kill_metres"),
		// How much more every third hit landed on a burning enemy deals while a buff runs, putting its fire out, read by
		// UCataclysmSelfBuffSkill::ThirdBurningHitMorePercent: "While Ashen Edge lasts, every third hit you land on a
		// burning enemy consumes its fire for 50% more damage" (DEM-SW-P-1).
		TEXT("buff_third_burning_hit_consumes_more_percent"),
		// How many seconds a kill adds to a running buff in place of its Fervour, read by
		// UCataclysmSelfBuffSkill::SecondsAKillAddsNotFervour: "While Cold Blood lasts your kills give no Fervour; instead
		// each adds 1 second to Cold Blood, up to 12 seconds" (DTH-SW-P-4).
		TEXT("buff_kills_add_seconds_not_fervour"),
		// For how many seconds after a buff ends its holder's attacks are quicker and reach less, read by
		// UCataclysmSelfBuffSkill::QuickShortGripSeconds: "When Grim Reach ends, your grip slides back: for 5 seconds your
		// attacks reach 2 meters less and are 40% faster" (DTH-SPR-P-4).
		TEXT("buff_end_quick_short_grip_seconds"),
		// VOID SKILLS THAT DRAG MORE THAN THEIR OWN BLOW DOES, the second Void batch, approved by the owner 2026-12-23. All
		// read by UCataclysmSkillTemplate::FromWornRows with the skill's own tags; no gameplay attribute and no base.
		// How near a splintered enemy must be to be dragged by a strike that does not hit it, and how far it is dragged:
		// "Beckon also drags every splintered enemy within 10 meters 2 meters closer to you" (VOI-FST-H-2).
		TEXT("strike_drags_the_splintered_within_metres"),
		TEXT("strike_drags_the_splintered_metres"),
		// How far away a strike finds the one enemy it drags to its user and then strikes: "Swallow reaches up to 8 meters: the
		// enemy is dragged to you, then struck" (VOI-FST-U-1).
		TEXT("strike_drags_its_target_from_metres"),
		// How near its point an enemy must be to be dragged there before a skill that lands at once strikes: "Crush first drags
		// every enemy within 5 meters to its point, but deals 20% less damage" (VOI-STF-H-1).
		TEXT("projectile_drags_first_within_metres"),
		// How near its holder an enemy must be to be dragged to them as a buff ends, and how long it is then knocked down: "When
		// Weight ends, every enemy within 6 meters is dragged to your feet and knocked down for 1 second" (VOI-HAM-P-1).
		TEXT("buff_end_drags_within_metres"),
		TEXT("buff_end_knocks_down_seconds"),
		// How fast the ground a skill leaves draws the enemies in it to its middle: "Dent's ground slopes inward: enemies in it
		// are drawn to its middle at 1 meter a second" (VOI-HAM-S-1).
		TEXT("ground_draws_metres_per_second"),
		// How long a strike leaves a hole where it was swung, how near an enemy must be for the hole to draw it, and how fast it
		// draws: "Collapse leaves a hole at your feet for 4 seconds that draws every enemy within 8 meters toward it at 2 meters
		// a second" (VOI-GS-U-1). Read by UCataclysmSkillTemplate::LeaveAHoleAt.
		TEXT("leaves_a_hole_seconds"),
		TEXT("hole_draws_within_metres"),
		TEXT("hole_draws_metres_per_second"),
		// WHERE A SKILL'S OWN PULL GOES INSTEAD, each 1 or absent: "Dark Star drags enemies to its own center instead of toward
		// you" (VOI-GS-S-1), "The arms of Snatch bring what they seize to your feet instead of to the point" (VOI-WHP-S-1), both
		// read by UCataclysmSkillTemplate::ApplyForcedMovementTo; "Vanishing Point drags the enemies it strikes to where you
		// arrive, not to where you left" (VOI-SPR-M-1), read by UCataclysmMovementSkill::ActivateAbility.
		TEXT("pulls_to_where_it_bursts"),
		TEXT("pulls_to_its_user"),
		TEXT("pulls_to_its_arrival"),
		// How long a shot hangs where it stopped before it bursts, drawing by the two of a hole above: "Dark Star hangs at its
		// point for 3 seconds before it bursts, and draws every enemy within 5 meters toward it at 1.5 meters a second"
		// (VOI-GS-S-2). Read by UCataclysmProjectileSkill as it fires.
		TEXT("hangs_before_it_bursts_seconds"),
		// THE VOID'S THIRD BATCH, 2026-12-23, each read by UCataclysmSkillTemplate::FromWornRows with the skill's own tags; no
		// gameplay attribute and no base.
		// Swallowed Light: "When Swallowed Light ends, what is left in its store bursts out: every enemy within 6 meters
		// takes that much damage" (VOI-GS-P-1).
		TEXT("store_bursts_at_end_within_metres"),
		// Swallowed Light: "While Swallowed Light lasts, it also swallows an enemy projectile that comes within 3 meters
		// of you, at most one each second: it does not hit you, and 40% of its damage goes into the store" (VOI-GS-P-2).
		TEXT("buff_swallows_a_shot_within_metres"),
		TEXT("buff_swallowed_shot_stores_percent"),
		// Fall Inward: "If Fall Inward drags at least 4 enemies, it is ready again at once, at most twice in a row" (VOI-
		// GS-M-1).
		TEXT("movement_ready_again_dragging"),
		TEXT("movement_ready_again_times"),
		// Hollow Edge: "If an enemy dies before Hollow Edge's second hit reaches it, that hit lands on the nearest enemy
		// within 6 meters instead" (VOI-DAG-P-1).
		TEXT("hits_again_passes_on_within_metres"),
		// Absent Cut: "Absent Cut also cuts up to 8 splintered enemies within 6 meters of you, for 40% of its damage each.
		// The bonus from behind counts only for the stab" (VOI-DAG-H-1).
		TEXT("strike_also_cuts_splintered_most"),
		TEXT("strike_also_cuts_splintered_within_metres"),
		TEXT("strike_also_cuts_splintered_percent"),
		// Appetite: "When Appetite kills an enemy, the health it still had is dealt as damage to the nearest other enemy
		// within 4 meters" (VOI-FST-P-1).
		TEXT("kill_below_passes_health_within_metres"),
		// Swallow: "When Swallow kills, every other enemy within 8 meters runs from you for 2 seconds. A Boss does
		// not run" (VOI-FST-U-2).
		TEXT("kill_frightens_within_metres"),
		TEXT("kill_frightens_seconds"),
		// Unmaking: "When an enemy cursed by Unmaking dies, the curse passes to the nearest enemy within 6 meters that
		// does not carry it, for 8 seconds" (VOI-WND-P-1).
		TEXT("curse_passes_on_within_metres"),
		TEXT("curse_passes_on_seconds"),
		// Null Bolt: "Null Bolt turns toward the nearest enemy ahead of it that carries no Void Splinter" (VOI-WND-H-1).
		TEXT("projectile_seeks_unsplintered"),
		// Silence: "When Silence ends on an enemy, or it dies before that, it screams: every other enemy within 3 meters
		// takes 60% weapon damage. An enemy takes at most 3 screams from one use" (VOI-WND-U-1).
		TEXT("silence_ends_in_a_scream_within_metres"),
		TEXT("silence_scream_percent"),
		TEXT("silence_screams_taken_most"),
		// Dread Whisper: "Enemies struck by Dread Whisper come to you instead of running away: for 3 seconds they walk
		// toward you and do not attack" (VOI-WND-S-1).
		TEXT("fear_draws_to_its_user"),
		// Shard Rain: "A shard that kills an enemy flies on to the nearest enemy within 6 meters" (VOI-STF-S-2).
		TEXT("projectile_flies_on_after_a_kill_metres"),
		// Many Arms: "Each enemy that dies in Many Arms adds one lash to it, up to 6 lashes more" (VOI-WHP-U-2).
		TEXT("strike_lashes_added_by_deaths"),
		// Feeding Dark: "The first time an enemy within Feeding Dark falls below half of its health, you get half of what
		// its death gives. A Boss pays as before" (VOI-ALL-A-1).
		TEXT("aura_pays_below_half_health_percent"),
		// Feeding Dark: "Each death within Feeding Dark also makes your running Support skill last 1 second longer, up to
		// 8 seconds for each use" (VOI-ALL-A-2).
		TEXT("aura_deaths_lengthen_support_seconds"),
		TEXT("aura_deaths_lengthen_support_most_seconds"),
		// Erasure: "Erasure's cut stays in the air for 2 seconds where you made it: each enemy that comes into it takes
		// 50% of the swing's damage, once" (VOI-GS-H-2).
		TEXT("strike_stays_seconds"),
		TEXT("strike_stays_percent"),
		// Long Dark: "While Long Dark lasts, each hit on an enemy within 5 meters throws it 3 meters away from you. Each
		// throw within 5 seconds of the last on the same enemy goes half as far" (VOI-SPR-P-1).
		TEXT("buff_blows_throw_the_near_within_metres"),
		TEXT("buff_blows_throw_the_near_metres"),
		// Lance of Nothing: "While your Axis stands, each Lance of Nothing also goes out from it, in the direction you
		// aim, for 50% of its damage" (VOI-SPR-H-2).
		TEXT("projectile_also_from_own_ground_percent"),
		// Axis: "Use Axis again while the spear stands to pull it back to your hand: every enemy within 8 meters of it is
		// dragged along to you and struck for 150% weapon damage, and the pull ends. A Boss is struck, not dragged" (VOI-
		// SPR-U-1).
		TEXT("ground_recalled_within_metres"),
		TEXT("ground_recalled_percent"),
		// Anchor: "When the enemy Anchor holds dies, the spear flies on to the nearest enemy within 8 meters and holds it
		// for 2 seconds, up to 3 more times" (VOI-SPR-S-2).
		TEXT("pin_flies_on_within_metres"),
		TEXT("pin_flies_on_times"),
		// Beckon: "Used on an enemy within 2 meters of you, Beckon throws it 5 meters toward your aim instead. Each enemy
		// it lands on takes 50% of the hit and is knocked back as well" (VOI-FST-H-1).
		TEXT("strike_throws_the_near_within_metres"),
		TEXT("strike_throws_the_near_metres"),
		// Step Between: "Step Between leaves a tear for 3 seconds between the place you left and the place you reached.
		// Each enemy that crosses it is silenced for 1.5 seconds and splintered, once" (VOI-WND-M-1).
		TEXT("blink_leaves_a_tear_seconds"),
		// Gravity Well: "Gravity Well follows your aim at 3 meters a second" (VOI-STF-P-1).
		TEXT("ground_follows_aim_metres_per_second"),
		// Gravity Well: "When Gravity Well ends, it closes: every enemy within 2 meters of its center takes 150% weapon
		// damage" (VOI-STF-P-2).
		TEXT("ground_closes_within_metres"),
		TEXT("ground_closes_percent"),
		// Crush: "A Crush that lands in your Gravity Well strikes every enemy in the well" (VOI-STF-H-2).
		TEXT("strikes_all_in_own_pulling_ground"),
		// Grasping Dark: "Where an enemy dies in Grasping Dark, more arms grow: they cripple and splinter every enemy
		// within 3 meters of that place until Grasping Dark ends, in up to 4 places" (VOI-WHP-P-1).
		TEXT("aura_grows_where_enemies_die_within_metres"),
		TEXT("aura_grows_most_places"),
		// Crack Together: "The enemies Crack Together drags to one place are bound for 3 seconds, up to 6 of them: each
		// takes 20% of the damage your hits deal to the others" (VOI-WHP-H-1).
		TEXT("strike_binds_seconds"),
		TEXT("strike_binds_most"),
		TEXT("bound_share_percent"),
		// Dent: "Using Dent inside your own dent makes that dent 1 meter wider, up to 8 meters, and starts its 5 seconds
		// again" (VOI-HAM-S-2).
		TEXT("strike_own_ground_widens_metres"),
		TEXT("strike_own_ground_widest_metres"),
		// Under Its Skin: "If the enemy you cut your way out of dies, you step at once into the nearest enemy within 6
		// meters and come out of it for 400%, up to 2 more times" (VOI-DAG-U-1).
		TEXT("inside_steps_on_within_metres"),
		TEXT("inside_steps_on_percent"),
		TEXT("inside_steps_on_times"),
		// Under Its Skin: "While you are inside an enemy, it walks where you aim and attacks other enemies, and you can
		// stay up to 4 seconds. The damage still stops growing after 2 seconds. A Boss does not obey" (VOI-DAG-U-2).
		TEXT("inside_stay_seconds"),
		TEXT("inside_host_obeys"),
		// Trade Places: "For 3 seconds after you trade places, every enemy within 8 meters of the place you left attacks
		// the enemy that now stands there. A Boss does not" (VOI-DAG-S-2).
		TEXT("swap_sets_on_partner_seconds"),
		TEXT("swap_sets_on_partner_within_metres"),
		// Null Bolt: "Where Null Bolt ends, an eye opens for 4 seconds: once a second it looses a bolt at the nearest
		// enemy within 10 meters for 25% weapon damage. You can have 3 eyes at once" (VOI-WND-H-2).
		TEXT("projectile_opens_an_eye_seconds"),
		TEXT("eye_bolt_within_metres"),
		TEXT("eye_bolt_percent"),
		TEXT("eyes_at_once"),
		// No Way Out: "For 4 seconds, an enemy that gets more than 6 meters away from the point of No Way Out is dragged
		// back to it, once" (VOI-STF-U-1).
		TEXT("landing_drags_back_seconds"),
		TEXT("landing_drags_back_beyond_metres"),
		// Fold Space: "Fold Space changes the two places: enemies within 5 meters of where you arrive are put where you
		// left, and those around where you left are put where you arrive. It does not drag them. A Boss stays where it is"
		// (VOI-STF-M-1).
		TEXT("blink_changes_the_two_places"),
		// Shard Rain: "Hold Shard Rain and its shards gather around you, one every 0.25 seconds, up to 8. Let go and all
		// of them fly at once at the enemy nearest your aim" (VOI-STF-S-1).
		TEXT("rack_gathers_while_held"),
		// Dragged Under: "Hold Dragged Under to stay under the floor for up to 2 seconds, with the enemies you took along.
		// Nothing can touch you, and each of them takes 50% weapon damage a second. Let go to come up" (VOI-WHP-M-1).
		TEXT("blink_held_under_seconds"),
		TEXT("blink_held_under_percent_per_second"),
		// Snatch: "The arms of Snatch stay at the point for 5 seconds and seize the next enemy that comes within 3 meters
		// of it as well, once" (VOI-WHP-S-2).
		TEXT("landing_seizes_the_next_seconds"),
		TEXT("landing_seizes_the_next_within_metres"),
		// Fallen Moon: "After it lands, the moon rolls on 10 meters, away from you: it pushes every enemy in its way along
		// and strikes each once for 150% weapon damage" (VOI-HAM-U-1).
		TEXT("landing_rolls_on_metres"),
		TEXT("landing_rolls_on_percent"),
		// Gravity Drop: "Hold Gravity Drop to hang above the point for up to 1.5 seconds: every enemy within 8 meters of
		// it is drawn toward it at 3 meters a second until you let go and fall" (VOI-HAM-M-1).
		TEXT("leap_held_hang_seconds"),
		TEXT("leap_hang_draws_within_metres"),
		TEXT("leap_hang_draws_metres_per_second"),
		// Fault: "Fault's second blow lands where you stand by then, not where the first one landed" (VOI-HAM-H-1), and "Just
		// before Fault's second blow, every enemy within 6 meters of its place is dragged 3 meters toward it" (VOI-HAM-H-2).
		TEXT("later_blow_where_you_stand"),
		TEXT("later_blow_drags_within_metres"),
		TEXT("later_blow_drags_metres"),
		// The percent of a burn tick on an enemy carrying a skill's hex that reaches the enemies near it, read by
		// UCataclysmDebuffSkill::BurnTickSplashPercent: "Each burn tick on a hexed enemy splashes 20% of its damage to
		// enemies within 3 meters" (DEM-WND-P-6).
		TEXT("debuff_burn_ticks_splash_percent"),
		// The health and damage of what a summon skill raises, as rows on a base of 100, read by
		// UCataclysmSummonSkill::HealthAndDamageShareOfWhatRises: "Exhume raises 2 Bone Reapers for the Fervour of one, each
		// with 40% less health and damage" (DTH-GAX-U-3).
		TEXT("summon_health_and_damage"),
		// How many more minions share the Fervour one of a summon skill's would reserve, read by `FervourReserveFor` in
		// CataclysmSkillTemplates.cpp with the skill's tags: "Exhume raises 2 Bone Reapers for the Fervour of one"
		// (DTH-GAX-U-3).
		TEXT("summon_reserve_shared_with"),
		// The percent of a strike's figure the enemies straight behind the user are struck for as well, read by
		// UCataclysmStrikeSkill::CracksBackPercent: "Searing Lash cracks behind you as well, for 70% of its damage"
		// (DEM-WHP-H-5).
		TEXT("strike_cracks_back_percent"),
		// The percent of weapon damage a strike's weapon deals around an enemy that was already pinned as it is torn out,
		// read by UCataclysmStrikeSkill::TearsOutOfPinnedPercent: "Impaling an enemy that is already pinned tears the spear
		// out: it deals 150%-250% weapon damage to everything within 3 meters and ends the pin" (DEM-SPR-H-4).
		TEXT("strike_tears_out_of_pinned_percent"),
		// The percent of all a cash-in dealt that the enemy struck loses as well, read by
		// UCataclysmStrikeSkill::CashInDealtToStruckPercent: "Quietus's strike also deals the enemy you strike 30%-50% of
		// everything its cash-in dealt; that added damage cannot be a critical strike" (DTH-FST-U-1).
		TEXT("cash_in_dealt_to_struck_percent"),
		// How many metres a skill's circle grows for each second its trap stood armed, read by
		// ACataclysmMinion::TrapBlastGrowsCmPerSecondFor with the tags of the skill the trap casts: "Your Impaler's spike
		// circle grows by 0.5 meters for each second it waits armed, up to 5 meters" (WAR-SPR-H-2).
		TEXT("trap_blast_grows_metres_per_second"),
		// Whether a projectile skill is fired from the player's gadget nearest the aim, read by
		// UCataclysmProjectileSkill::FiredFromAGadgetWithRows: "Your Armor Piercing Bolt is fired from your gadget nearest
		// your aim, if one stands, and flies 14 meters from there".
		TEXT("projectile_fired_from_a_gadget"),
		// The most enemies a tether binds, a total of which the largest row counts, read by
		// UCataclysmProjectileSkill::TetherMostEnemies: "Tether binds up to 3-4 enemies into one burning web instead of 2"
		// (DEM-WHP-S-2).
		TEXT("tether_most_enemies"),
		// The percent more damage a strike turned onto one heavily armoured enemy deals it for each other enemy the strike
		// would have hit, read by UCataclysmStrikeSkill::OntoOneArmouredPercentPerOther: "When a heavily armoured enemy
		// stands in your Sundering Arc, the arc strikes only that enemy, for 25% more damage for each other enemy in it"
		// (WAR-GAX-H-6).
		TEXT("strike_onto_one_armoured_percent_per_other"),
		// The percent more damage a strike deals an enemy that is knocked down, once a knockdown, read by
		// UCataclysmStrikeSkill::MoreToTheDownedPercent: "Molten Crush on an enemy that is knocked down does not knock it
		// back: it deals 60% more damage and keeps it down 2 seconds longer, once each time it is knocked down"
		// (DEM-HAM-H-5).
		TEXT("strike_more_to_the_downed_percent"),
		// For how many seconds longer a strike keeps an enemy down that is knocked down, once a knockdown, read by
		// UCataclysmStrikeSkill::KeepsDownLongerSeconds: the same sentence.
		TEXT("strike_keeps_down_longer_seconds"),
		// For how many seconds the trap a skill places stands and strikes each enemy once, instead of being used up, read by
		// UCataclysmSkillTemplate::TrapCutsEachForSeconds as the trap is placed: "Your Gut Wire is not used up: it cuts each
		// enemy that crosses it, once each, for 5 seconds" (WAR-DAG-H-2).
		TEXT("trap_cuts_each_for_seconds"),
		// The percent of a stab that the wound it leaves bursts for, and how far round it in metres, read by
		// UCataclysmStrikeSkill::WoundBurstsPercent and WoundBurstMetres: "The wound Emberpierce leaves bursts 2 seconds
		// later for 60%-80% of the stab's damage in a 2.5 meter radius" (DEM-DAG-H-1).
		TEXT("strike_wound_bursts_percent"),
		TEXT("strike_wound_burst_metres"),
		// How near a strike's own ground must lie for the strike to be swung from it as well, in metres, and the percent of
		// the swing that deals whoever the swing itself did not reach, read by
		// UCataclysmStrikeSkill::StrikesFromOwnGroundWithinCm and StrikesFromOwnGroundPercent: "Molten Cleave also swings
		// from every patch of its own slag within 8 meters, dealing 50% damage to enemies the cleave itself did not reach"
		// (DEM-GAX-H-6).
		TEXT("strike_from_own_ground_metres"),
		TEXT("strike_from_own_ground_percent"),
		// How far away the enemy that last hit the user may stand for a strike to go to it, in metres, read by
		// UCataclysmStrikeSkill::CarriesYouToLastStrikerCm at the press: "Searing Hook strikes the enemy that last hit you,
		// if you can see it within 10 meters, carrying you to it" (DEM-FST-H-1).
		TEXT("strike_carries_you_to_last_striker_metres"),
		// How far a strike looks for another enemy to lay a Necrosis on that it tears out of the first it strikes, in
		// metres, read by UCataclysmStrikeSkill::MovesNecrosisWithinCm: "Your Soul Lash tears your Necrosis out of the first
		// enemy it strikes and lays one twice as strong as the lash's own on the nearest other enemy within 4 meters"
		// (DTH-WHP-H-7).
		TEXT("strike_moves_necrosis_metres"),
		// The share of its walking speed at which a player walks while it holds a swing, in place of standing still, read by
		// UCataclysmStrikeSkill::WalksWhileHoldingPercent: "You can walk at 30% speed while holding Backswing, but a full hold
		// takes 3 seconds" (DEM-GS-H-2). The longer hold is shape_charge_time's.
		TEXT("hold_walk_speed_percent"),
		// How many more enemies a skill that puts nothing in the air strikes after the first, going from each to the nearest
		// not yet struck, and how far each of those steps reaches, in metres, read by
		// UCataclysmProjectileSkill::ArcsOnToWithRows and ArcsOnCmWithRows where it lands: "Compel's lance arcs on to 2-3
		// more enemies within 6 meters, and your minions split their strike between all of them" (DEM-STF-H-2).
		TEXT("projectile_arcs_on_to"),
		TEXT("projectile_arcs_on_metres"),
		// How long a lance each minion a projectile detonates drives at the nearest enemy no lance has struck, in metres,
		// read by UCataclysmProjectileSkill::DetonatedMinionsLanceCm where the projectile finishes: "Every minion your
		// Marrow Lance detonates drives an 8 meter bone lance of its own at the nearest enemy no lance has struck; those
		// lances detonate no more minions" (DTH-STF-H-1).
		TEXT("detonated_minions_lance_metres"),
		// Whether a leap throws the weapon to where it would have landed instead
		// of moving the player, read by
		// UCataclysmMovementSkill::ThrowsTheWeapon with the skill's tags.
		// Infernal Plunge's skill enchantment, DEM-GAX-M-6, accepted 2026-12-13:
		// "throws the greataxe instead of you". No gameplay attribute and no
		// base.
		TEXT("movement_throws_the_weapon"),
		// How far around the player a projectile skill's single swing reaches,
		// in metres, instead of firing anything, read by
		// UCataclysmProjectileSkill::SwungAroundCm with the skill's tags.
		// Gallows Chain's skill enchantment, DTH-WHP-S-6, accepted 2026-12-13:
		// "swung once around you instead of thrown: it hooks every enemy within
		// 6 meters". No gameplay attribute and no base.
		TEXT("projectile_swung_around_metres"),
		// The seconds one skill's base cooldown is set to, before cooldown
		// recovery applies, read by UCataclysmGameplayAbility::GetBaseCooldown
		// with the skill's tags. Gallows Chain's skill enchantment, DTH-WHP-S-6,
		// accepted 2026-12-13: "but its cooldown is 4 seconds". No gameplay
		// attribute and no base.
		TEXT("skill_cooldown_seconds"),
		// How far away a summon is thrown, in metres: it lands at the aimed point
		// within that distance after a lobbed flight, instead of rising at the
		// caster, read by UCataclysmSummonSkill::ThrownCm with the skill's tags.
		// Summon Imp's skill enchantment, DEM-STF-S-6, accepted 2026-12-13:
		// "the imp lands at the aimed point up to 12 meters away". No gameplay
		// attribute and no base.
		TEXT("summon_thrown_metres"),
		// The weapon damage per cent of a summon's burst as it arrives, for a
		// summon whose row states no damage of its own, read by
		// UCataclysmSummonSkill::ArrivalDamagePercent with the skill's tags.
		// The same line: "bursts for 80% weapon damage in 3 meters as it
		// arrives". No gameplay attribute and no base.
		TEXT("summon_arrival_damage_percent"),
		// The seconds a worn trap waits after each lash before it is armed again;
		// a trap skill holding it is placed on the player, goes where the player
		// goes and is never used up, read by
		// UCataclysmSkillTemplate::TrapWornRearmSeconds with the skill's tags. Snare
		// Line's skill enchantment, WAR-WHP-S-2, accepted 2026-12-13: "worn
		// instead of placed ... once every 3 seconds". No gameplay attribute and
		// no base.
		TEXT("trap_worn_rearm_seconds"),
		// How far from the player a strike may be cast on the enemy nearest the
		// aimed point, in metres, striking round that enemy instead, read by
		// UCataclysmStrikeSkill::CastOnAimedEnemyCm with the skill's tags.
		// Reaping Hour's skill enchantment, DTH-DAG-U-1, accepted 2026-12-13:
		// "can be cast on the enemy you aim at within 20 meters". No gameplay
		// attribute and no base.
		TEXT("strike_cast_on_aimed_enemy_metres"),
		// The radius in metres of the circle a thrown projectile flies round the
		// player instead of flying out, read by
		// UCataclysmProjectileSkill::OrbitCm with the skill's tags. Skirmish's
		// skill enchantment, WAR-SW-S-2, accepted 2026-12-13: "circles you at 3
		// meters for 4 seconds instead of flying". No gameplay attribute and no
		// base.
		TEXT("projectile_orbit_metres"),
		// How long a circling projectile circles, in seconds, read by
		// UCataclysmProjectileSkill::OrbitSeconds with the skill's tags. The same
		// line. No gameplay attribute and no base.
		TEXT("projectile_orbit_seconds"),
		// The seconds one turn of that circle takes; it strikes an enemy at most
		// once a turn, read by UCataclysmProjectileSkill::OrbitSecondsPerTurn with
		// the skill's tags. The same line, ruled 2026-12-13 (Q1): "once every 0.5
		// seconds". No gameplay attribute and no base.
		TEXT("projectile_orbit_seconds_per_turn"),
		// The radius in metres of a ring of wall raised round the caster instead
		// of a wall along a line, read by UCataclysmSkillTemplate::WallRingCm with
		// the skill's tags. Upthrust's skill enchantment, DEM-HAM-S-2, accepted
		// 2026-12-13: "a 5 meter ring of rock around you instead of a line". No
		// gameplay attribute and no base.
		TEXT("terrain_wall_ring_metres"),
		// The most seconds a held leap keeps the player sunk where they stand,
		// untouchable, before its landing's burst goes off there instead of a
		// leap, read by UCataclysmMovementSkill::HeldSinkSeconds with the skill's
		// tags. Barrow Leap's skill enchantment, DTH-GS-M-4, accepted 2026-12-13:
		// "for up to 2 seconds nothing can touch you". No gameplay attribute and
		// no base.
		TEXT("leap_held_sink_seconds"),
		// How many times a thrown projectile comes down along the aim, striking round each landing, instead of flying
		// on or glancing, read by UCataclysmProjectileSkill::SkipLandingsWithRows with the skill's tags. Thrown Axe's
		// skill enchantment, WAR-AXE-S-4, accepted 2026-12-13: "it lands 3 times, 4 metres apart, and each landing
		// strikes every enemy within 2 metres". No gameplay attribute and no base.
		TEXT("projectile_skips"),
		// The metres between one landing of a skipping projectile and the next, the first that far from the thrower,
		// read by UCataclysmProjectileSkill::SkipCm with the skill's tags. The same line. No gameplay attribute and no
		// base.
		TEXT("projectile_skip_metres"),
		// The metres a skipping projectile strikes round each landing, read by UCataclysmProjectileSkill::SkipRadiusCm
		// with the skill's tags. The same line. No gameplay attribute and no base.
		TEXT("projectile_skip_radius_metres"),
		// The mana each axe of a held rack costs; above nought a rack throws for as long as its key is held, read by
		// UCataclysmProjectileSkill::HeldRackManaPerThrow with the skill's tags. Butcher's Bill's skill enchantment,
		// DEM-AXE-U-5, accepted 2026-12-13: "costing 3 mana for each axe thrown". No gameplay attribute and no base.
		TEXT("rack_held_mana_per_throw"),
		// The most wisps a snare holds instead of letting them loose, released by its next use, read by
		// UCataclysmSkillTemplate::SnareBanksUpTo with the skill's tags. Soul Snare's skill enchantment, DTH-WND-P-7,
		// accepted 2026-12-13: "holds up to 6 of the wisps it frees". No gameplay attribute and no base.
		TEXT("snare_banked_wisps_most"),
		// The seconds a thrown strike's weapon stays in the wound, refusing that
		// skill alone until it returns, read by
		// UCataclysmStrikeSkill::ThrownLodgesSeconds with the skill's tags.
		// Gravepoint's skill enchantment, DTH-DAG-H-6, ruled 2026-12-12: "the
		// dagger stays in the wound and Gravepoint cannot be used again until it
		// returns 4 seconds later". No gameplay attribute and no base.
		TEXT("strike_thrown_lodges_seconds"),
		// Whether a move that requires an enemy goes to the aimed point when none
		// is in reach, read by UCataclysmMovementSkill::GoesToTheAimWithoutATarget
		// with the skill's tags. Emberhaul's skill enchantment, DEM-AXE-M-3,
		// accepted 2026-12-12: "can be thrown at a wall or the ground within 12
		// meters when no enemy is in line". No gameplay attribute and no base.
		TEXT("movement_goes_to_aim_without_target"),
		// Whether a move is launched forward through enemies, with a blink's
		// blast at the landing only, read by UCataclysmMovementSkill::
		// GoesForwardThroughEnemiesFor with the skill's tags. Recoil Dash's skill
		// enchantment, WAR-2HXB-M-5, accepted 2026-12-12: "Your Recoil Dash
		// launches you forward through enemies instead of back, and its blast
		// goes off where you land". No gameplay attribute and no base.
		TEXT("movement_forward_through_enemies"),
		// How far behind a strike it also strikes, in metres, and for what
		// percent of the swing's blow, read by UCataclysmStrikeSkill::
		// RearReachCm and RearDamagePercent with the skill's tags. Reaping Arc's
		// skill enchantment, DTH-SPR-H-7, accepted 2026-12-12: "striking every
		// enemy within 2 meters at your back for 50% of the sweep's damage". No
		// gameplay attribute and no base.
		TEXT("strike_rear_metres"),
		TEXT("strike_rear_damage_percent"),
		// How long, end to end, in metres, the crack a self buff's blow leaves
		// is, read by UCataclysmSelfBuffSkill::CrackLengthCm with the skill's
		// tags. Groundbreaker's skill enchantment, DEM-HAM-P-3, accepted
		// 2026-12-12: "Groundbreaker's fissures run as 5 meter cracks in the
		// direction of your blow instead of 2 meter patches". No gameplay
		// attribute and no base.
		TEXT("terrain_crack_metres"),
		// The metres around where a lobbed projectile lands that it strikes, and
		// the lob itself, read by UCataclysmShapeParamRows::ParamsFor with the
		// skill's tags. Bolas's skill enchantment, WAR-FST-S-4, accepted
		// 2026-12-12: "Your Bolas are lobbed to the aimed spot and wrap every
		// enemy within 2.5 metres of where they land". No gameplay attribute and
		// no base.
		TEXT("projectile_lobbed_radius_metres"),
		// Whether a rack's projectiles are loosed at once in a ring, read by
		// UCataclysmProjectileSkill::RingsAtOnce with the skill's tags. Restless
		// Spirits' skill enchantment, DTH-WND-S-5, accepted 2026-12-12: "Your
		// Restless Spirits are loosed all at once in a ring around you". No
		// gameplay attribute and no base.
		TEXT("projectile_ring_at_once"),
		// Whether a press while a use's one projectile is out takes the thrower
		// to it, read by UCataclysmProjectileSkill::RecastGoesToIt with the
		// skill's tags. Wraith Knife's skill enchantment, DTH-DAG-S-2, accepted
		// 2026-12-14: "Casting Wraith Knife again while it is out takes you to
		// the knife". No gameplay attribute and no base.
		TEXT("projectile_recast_goes_to_it"),
		// The seconds a use's one projectile stands where it stopped, waiting to
		// be recalled, read by UCataclysmProjectileSkill::StaysSeconds with the
		// skill's tags. Soul Lance's skill enchantment, DTH-SPR-S-1, accepted
		// 2026-12-14: "Your Soul Lance stays in the ground where it stops for 6
		// seconds". No gameplay attribute and no base.
		TEXT("projectile_stays_seconds"),
		// How far from the character, in metres, a return skill's mark is placed
		// at the aimed point, read by UCataclysmMovementSkill::MarkAtAimWithRowsCm
		// with the skill's tags. Echo's skill enchantment, DEM-DAG-S-4, accepted
		// 2026-12-12: "Echo places its after-image where you aim, up to 10
		// meters away, instead of where you stand". No gameplay attribute and no
		// base.
		TEXT("movement_mark_at_aim_metres"),
		// Whether a return leaves a fresh mark where the character stood as it
		// returned, read by UCataclysmMovementSkill::ReturnLeavesAMark with the
		// skill's tags. Grave Return's skill enchantment, DTH-WND-M-3, accepted
		// 2026-12-14: "Returning leaves a new shade where you were, so you may
		// return again within 8 seconds". No gameplay attribute and no base.
		TEXT("movement_return_leaves_a_mark"),
		// How far from where a return was pressed, in metres, the enemies it
		// carries to its mark stand, read by
		// UCataclysmMovementSkill::ReturnCarriesCm with the skill's tags. Grave
		// Return's skill enchantment, DTH-WND-M-6, accepted 2026-12-14: "every
		// enemy within 4 meters of where you left is dragged with you". No
		// gameplay attribute and no base.
		TEXT("movement_return_carries_metres"),
		// Whether a move that requires an enemy trades places with it, read by
		// UCataclysmMovementSkill::SwapsWithTarget with the skill's tags. Pale
		// Stride's skill enchantment, DTH-SW-M-5, accepted 2026-12-14: "Your Pale
		// Stride swaps places with its target, cutting and Crippling it where
		// you stood". No gameplay attribute and no base.
		TEXT("movement_swaps_with_target"),
		// How far from where a leap began, in metres, the enemies it carries to
		// where it lands stand, read by UCataclysmMovementSkill::LeapCarriesCm
		// with the skill's tags. Soul Herd's skill enchantment, DTH-WHP-M-1,
		// accepted 2026-12-14: "Your Soul Herd drags every enemy within 6 meters
		// of where you leave along with you to where you land". No gameplay
		// attribute and no base.
		TEXT("movement_leap_carries_metres"),
		// How far past the enemy aimed at, in metres, a leap lands, read by
		// UCataclysmMovementSkill::VaultsOverCm with the skill's tags. Pale
		// Vault's skill enchantment, DTH-SPR-M-4, accepted 2026-12-14: "you vault
		// over it, landing 3 meters beyond". No gameplay attribute and no base.
		TEXT("movement_vaults_over_metres"),
		// The share of what would reach this character's health that is taken
		// later instead, as a percent, and the seconds it is drained over. Both
		// read by UCataclysmDelayedDamage::DelayShare where a blow's damage
		// reaches health. Ruled 2026-10-12: "25%-50% of damage taken is dealt
		// over 4-8 seconds". Flat; either at nought delays nothing. No gameplay
		// attribute and no base.
		TEXT("damage_taken_delayed_percent"),
		TEXT("damage_taken_delayed_seconds"),
		// How much more effective an aura skill's five figures are, read by
		// UCataclysmAuraSkill::MoreEffective with the aura's tags: where a pulse
		// deals its damage, lays its named debuff and helps its allies, and
		// where a blow its holder takes returns health. Ruled 2026-10-13: "Your
		// auras are 20%-50% more effective". A more row. No gameplay attribute
		// and no base.
		TEXT("aura_effect"),
		// How much more potent a buff a skill of the character's lays is, read
		// by UCataclysmSelfBuffSkill::MorePotent with that skill's tags: where a
		// self buff grants its More damage, and where an aura gives its allies
		// their damage bonus. Ruled 2026-10-13: "Buff effects you apply are
		// 20%-40% more potent". A more row. No gameplay attribute and no base.
		TEXT("buff_potency"),
		// The percent less that a character deals while it carries at least one
		// debuff the holder of this stat applied. Read by
		// UCataclysmDebuffs::NoteLaid where a debuff is put on another character,
		// and kept on that character for UCataclysmSkillEffects::WeaponDamageOf.
		// Ruled 2026-10-13: "Applying a debuff to an enemy reduces their damage
		// output by 10%-20%". Flat; nought cuts nothing. No gameplay attribute
		// and no base.
		TEXT("debuffed_enemies_deal_less_percent"),
		// Whether this character is given no debuff and lays none, read by
		// UCataclysmDebuffs::HoldsImmuneAndAppliesNone for the refusal the four
		// functions that put a debuff on a character make, and for the step that
		// removes what a holder already carries. Ruled 2026-10-13: "You are
		// immune to debuffs but also cannot apply them". A flag. No gameplay
		// attribute and no base.
		TEXT("immune_to_debuffs_and_applies_none"),
		// The chance, in percent, that a damage over time ailment this character
		// applied explodes when it ends by time, read where such an effect is
		// removed, in UCataclysmSkillEffects, with the tags the ended effect
		// granted. Ruled 2026-10-13: "Your burn effects have a 20%-40% chance to
		// explode for double their remaining damage when they expire". Flat;
		// nought is no chance. No gameplay attribute and no base.
		TEXT("dot_explodes_at_expiry_chance"),
		// The flag by which a summoner's gadgets choose the enemy with the most
		// health within their reach, read by
		// ACataclysmMinion::MostHealthWithinReach where the shared brain chooses
		// a target, with the gadget's type tags. Ruled 2026-10-13: "Your gadgets
		// prioritize the highest HP enemy within their range instead of the
		// nearest". A flag. No gameplay attribute and no base.
		TEXT("gadgets_target_most_health"),
		// How many seconds apart a summoner's gadgets fire at every enemy
		// within their reach, read by ACataclysmMinion::VolleyEverySeconds on
		// the gadget's step: the shortest of the summoner's flat rows that
		// match the gadget's type tags, and not their sum. Ruled 2026-10-13:
		// "Gadgets fire at all enemies within range simultaneously once every
		// 5-8 seconds". Nought is no such rule. No gameplay attribute and no
		// base.
		TEXT("gadget_volley_every_seconds"),
		// The flag by which a summoner's gadget that kills an enemy with a blow
		// of its own strikes once more, at the nearest enemy within its reach,
		// read at the end of ACataclysmMinion::AttackTarget with the gadget's
		// type tags. Ruled 2026-10-13: "When a gadget kills an enemy, it fires
		// an additional burst at the nearest enemy within its range". A flag.
		// No gameplay attribute and no base.
		TEXT("gadgets_burst_on_kill"),
		// The flag by which a summoner's gadgets take no damage from any blow,
		// and the percent of a gadget's maximum health as placed that it loses
		// each second. Both read by ACataclysmMinion::StepNoDamageAndDrain on
		// the gadget's step, with the gadget's type tags. Ruled 2026-10-13:
		// "Your gadgets are invincible but lose 5% of their maximum HP per
		// second passively". Flat; each at nought does nothing. No gameplay
		// attribute and no base.
		TEXT("gadgets_take_no_damage"),
		TEXT("gadget_health_lost_percent_per_second"),
		// The flag by which a summoner's gadgets cast a copy of the last skill
		// the summoner used, at their own target, every 2 seconds, read by
		// ACataclysmMinion::StepSkillCopy on the gadget's step with the
		// gadget's type tags. Ruled 2026-10-14: "Gadgets copy the last skill
		// you used and fire it at their target once every 2 seconds". A flag.
		// No gameplay attribute and no base.
		TEXT("gadgets_copy_your_last_skill"),
		// The flag by which a skill in the Ultimate slot has no cooldown and
		// its mana cost doubles with each paid use of it in the dungeon, read by
		// UCataclysmGameplayAbility::UltimateCostDoublesByARow with no tags,
		// from GetBaseCooldown, ManaCostFor and CommitAndBegin. Ruled
		// 2026-10-14, for Mana Weaver's ten-piece bonus: "Your ultimate ability
		// no longer has a cooldown. Instead, its mana cost is doubled every time
		// you use it". A flag. No gameplay attribute and no base.
		TEXT("ultimate_cost_doubles_instead_of_cooldown"),
		// The percent of what reaches a nearby ally's health that its wearer
		// takes as a blow of its own, read by
		// UCataclysmAllyDamageShare::PercentHeldBy with no tags, from the damage
		// branch of UCataclysmVitalAttributeSet. Ruled 2026-10-15, for "You take
		// 5%-15% damage done to nearby allies". No gameplay attribute and no
		// base.
		TEXT("damage_done_to_nearby_allies_taken_percent"),
		// The percent of a point-blank skill's own blow, priced for an ally,
		// that each ally inside its area is struck for, read by
		// UCataclysmAreaShareOnAllies::PercentHeldFor with the skill's tags.
		// Ruled 2026-10-15, for "Your AOE skills deal 50%-75% of their damage
		// to nearby allies as well as enemies". No gameplay attribute and no
		// base.
		TEXT("aoe_skill_damage_to_nearby_allies_percent"),
		// The flag by which a slot's key places a skill gadget instead of
		// casting the slot's skill, read by
		// UCataclysmAbilitySystemComponent::SlotIsASkillGadget with the slot's
		// skill tags, the way skill_locked is asked. Ruled 2026-10-16, for the
		// four "Your heavy attack / special ability / support ability /
		// ultimate ability is converted into a deployable gadget" rows: a flat
		// 1 whose Required Tags is the slot's tag. A flag. No gameplay
		// attribute and no base.
		TEXT("skill_slot_is_a_gadget"),
		// The per cent chance the Null Emperor ten-piece's aura consumes an
		// enemy's shot in flight, read by UCataclysmVoidAura::ConsumeChanceOf
		// with no tags while the wearer holds ten Void, from
		// ACataclysmProjectile::Step. Ruled 2026-10-17 (O9), for "While you
		// have at least 10 stacks of Void, you gain an aura of void energy that
		// has a 50% chance to consume enemy projectiles". Flat. No gameplay
		// attribute and no base.
		TEXT("void_aura_projectile_consume_chance"),
		// The flag by which a commander's death blast (Shared Ruin's two stats,
		// above) deals Death damage, and the seconds a Tyrant's Minion lasts,
		// both read off the commander by ACataclysmMinion when a minion or
		// thrall of its dies: the flag in DeathBlast, the seconds in
		// SummonTyrantsMinion from UCataclysmVitalAttributeSet::
		// NotifyIfHealthReachedZero. Ruled 2026-10-18, for Tyrant's Chains'
		// six-piece. Flat; each at nought does nothing. No gameplay attribute
		// and no base.
		TEXT("minion_death_blast_deals_death"),
		TEXT("minion_death_summons_tyrants_minion_seconds"),
		// The three figures of a reprieve from a lethal blow that ends in
		// death unless a kill is made: the seconds between reprieves, above
		// zero meaning one may be given, the seconds of no damage and of the
		// window to make the kill, and the rarity rung that kill must reach,
		// at nought no sentence. Read by UCataclysmAbilitySystemComponent::
		// LethalHitReprieveFigure from UCataclysmVitalAttributeSet::
		// PostGameplayEffectExecute when a blow or a tick would kill. Ruled
		// 2026-10-18, for the Demon King's Regalia's ten-piece. Flat. No
		// gameplay attribute and no base.
		TEXT("lethal_hit_reprieve_every_seconds"),
		TEXT("lethal_hit_reprieve_seconds"),
		TEXT("lethal_hit_reprieve_kill_rarity_at_least"),
		// Brute's Heart's Ground Pound: the seconds from one pound to the next,
		// the per cent of the wearer's armour each enemy struck takes, the
		// radius, the stun and the seconds a kill takes off the time left. Each
		// read with no tags by UCataclysmGroundPound::StatOf, from its Step on
		// the regeneration step and, for the last, from NoteKill. Ruled
		// 2026-10-17 (#5) and 2026-10-18 (Q1-Q5), for the ten-piece bonus.
		// Flat; the seconds at nought arm nothing. No gameplay attribute and no
		// base.
		TEXT("ground_pound_every_seconds"),
		TEXT("ground_pound_percent_of_armor"),
		TEXT("ground_pound_radius_metres"),
		TEXT("ground_pound_stun_seconds"),
		TEXT("ground_pound_seconds_off_per_kill"),
		// Warlord's Will's Warhound: the per cent chance a landed blow taken
		// summons one, the seconds it lasts, the per cent of the wearer's armour
		// each of its hits deals, and the seconds each hit taunts the enemy
		// struck. Each read with no tags off the wearer by ACataclysmMinion: the
		// chance in RollForWarhoundOnHitTaken from UCataclysmAbilitySystemComponent::
		// NoteHitTaken, the seconds in SummonWarhound, the armour in WarhoundBlow
		// and the taunt in AttackTarget. Ruled 2026-10-17 (#6) and 2026-10-18
		// (Q1-Q5), for the six-piece bonus. Flat; the chance or the seconds at
		// nought summon nothing. No gameplay attribute and no base.
		TEXT("warhound_summon_chance"),
		TEXT("warhound_seconds"),
		TEXT("warhound_percent_of_armor"),
		TEXT("warhound_taunt_seconds"),
		// Brute's Heart's taunt aura: the share of maximum health the wearer must
		// be strictly below, the seconds from one beat to the next, how far an
		// enemy is taunted from, and the seconds each beat taunts it for. Each read
		// with no tags off the wearer by UCataclysmTauntAura::Step, on the
		// regeneration step. Ruled 2026-10-17 (#6) and 2026-10-18 (Q1-Q4), for the
		// six-piece bonus. Flat; any at nought arms nothing. No gameplay attribute
		// and no base.
		TEXT("taunt_aura_below_health_percent"),
		TEXT("taunt_aura_every_seconds"),
		TEXT("taunt_aura_radius_metres"),
		TEXT("taunt_aura_taunt_seconds"),
		// The seconds between a Tyrant's Minion's casts of its commander's
		// Ultimate, read off the commander with no tags by ACataclysmMinion::
		// TyrantsUltimateSecondsBetweenCasts, from TyrantsMinionStep on the
		// regeneration step. Ruled 2026-10-17 (#7) and 2026-10-18 (T1-T7), for
		// Tyrant's Chains' ten-piece. Flat; at nought nothing is cast. No
		// gameplay attribute and no base.
		TEXT("tyrants_minion_casts_ultimate_every_seconds"),
		// The flag by which a minion's or thrall's death leaves a Soul, read off
		// the commander with no tags by ACataclysmReaperSoul::LeaveFor, from the
		// commander's death hook. Ruled 2026-10-17 (#8) and 2026-10-18 (R1-R8),
		// for Reaper's Embrace's six-piece. Flat 1; at nought no Soul is left. No
		// gameplay attribute and no base.
		TEXT("minion_death_leaves_soul"),
		// The cull per stack of Soul Strike, read off the wearer with no tags by
		// UCataclysmAbilitySystemComponent::CullSharePercentAgainst when its hit
		// lands; and the flag by which a kill spawns one minion of the first
		// summon skill held, read off the killer with no tags by
		// UCataclysmSummonSkill::SpawnOneAtAKill. Ruled 2026-10-17 (#9) and
		// 2026-10-19 (C1-C8), for Reaper's Embrace's ten-piece. A flat 5 and a
		// flat 1; at nought nothing is culled and nothing spawned. No gameplay
		// attribute and no base.
		TEXT("cull_percent_per_soul_strike_stack"),
		TEXT("minion_kill_spawns_minion"),
		// Chronomancer's Time-Lock's temporal rift: the seconds from one rift to
		// the next, its radius, its base length, the seconds each enemy caught
		// adds, the most its whole length may be, the stun on each enemy caught,
		// and how much more damage a frozen enemy takes. Each read with no tags
		// off the wearer by UCataclysmTimeLockRift::StatOf, from its Step on the
		// regeneration step. Ruled 2026-10-08, 2026-10-17 (#10) and 2026-10-19
		// (K1-K9), for the ten-piece bonus. Flat; the seconds between rifts at
		// nought arm nothing. No gameplay attribute and no base.
		TEXT("time_lock_rift_every_seconds"),
		TEXT("time_lock_rift_radius_metres"),
		TEXT("time_lock_rift_seconds"),
		TEXT("time_lock_rift_seconds_per_enemy"),
		TEXT("time_lock_rift_most_seconds"),
		TEXT("time_lock_rift_stun_seconds"),
		TEXT("time_lock_rift_damage_taken_more_percent"),
		// The flag by which a character refuses the buffs other characters give
		// it, read off the RECEIVER with no tags by
		// UCataclysmAbilitySystemComponent::RefusesBuffsFromAllies, which the
		// shared buffs' step and an aura's two passes over its allies ask of each
		// ally. Ruled 2026-10-19, for "You cannot benefit from buffs applied by
		// allies". Flat 1. No gameplay attribute and no base.
		TEXT("ally_buffs_refused"),
		// The flag by which a wearer's own deployable's blast strikes the wearer
		// standing inside it, read off the wearer with no tags by
		// UCataclysmDeployableSelfBlast::HeldBy, at the five places a
		// deployable's blast is struck. Ruled 2026-10-19 (B1-B6), for "Your
		// deployables and traps deal full damage to you if you are within their
		// blast radius", the deployable half. Flat 1; at nought nobody is
		// struck. No gameplay attribute and no base.
		TEXT("deployable_blasts_strike_self"),
		// The skill trap, ruled 2026-10-19 (T1-T19), for "Your heavy attack /
		// special ability / ultimate ability is converted into a placeable trap".
		// The flag by which a slot's press places a trap, read with the slot's
		// skill tags by UCataclysmAbilitySystemComponent::SlotIsASkillTrap, flat
		// 1 requiring the slot's tag; and the two increases a trap's arming and
		// its trigger radius are read by, with the trap's type tags, by
		// ACataclysmMinion::SkillTrapArmingSecondsFor and
		// SkillTrapTriggerRadiusCmFor. No gameplay attribute and no base.
		TEXT("skill_slot_is_a_trap"),
		TEXT("trap_arming_speed"),
		TEXT("trap_trigger_radius"),
		// Traps layer 3, ruled 2026-10-21 (M2), for "Traps do not expire, they
		// remain armed until triggered": the flag under which a trap is placed
		// with no life span, read off the player with `Type.Trap` by
		// ACataclysmMinion::SkillTrapsDoNotExpireFor. No gameplay attribute and no
		// base. (M1's trap cap bonus went with the cap, issue #2787.)
		TEXT("traps_do_not_expire"),
		// DELAYED FUSE'S TWO, ruled by the coordinating session on 2026-11-25 (the C1 plan): its extra arming second, read
		// off the player with the trap's type tags by ACataclysmMinion::SkillTrapArmingSecondsFor; and its flag sparing a
		// trap still arming, read with Type.Trap by ACataclysmMinion::SetOffSkillTrapsNear. No gameplay attribute and no
		// base.
		TEXT("trap_arming_seconds_added"),
		TEXT("traps_not_set_off_while_arming"),
		// How far a use of a row that places a trap throws it toward the aim, in metres, read by
		// UCataclysmSkillTemplate::TrapThrownCm with the skill's tags where UCataclysmSkillTemplate::PlaceItsTrapInstead
		// places it: "Your Proximity Mine can be thrown up to 10 metres instead of planted at your feet" (WAR-DAG-S-3,
		// ruled 2026-12-09). No gameplay attribute and no base.
		TEXT("trap_thrown_metres"),
		// And how far a self buff whose row lays ground throws it, the caster blinking after: "Your Smoke Bomb is thrown up
		// to 10 metres and you blink into the cloud" (WAR-DAG-P-4, accepted 2026-12-10). Read by
		// UCataclysmSelfBuffSkill::ActivateAbility through BuffGroundThrownCm. No gameplay attribute and no base.
		TEXT("buff_ground_thrown_metres"),
		// THIN AIR, the Saboteur rework of 2026-12-02 (the owner's ruling 4): the metres beyond which a moving
		// player cannot be chosen as a target, read off the player with no tags by
		// UCataclysmAbilitySystemComponent::IsHiddenByThinAirFrom. No gameplay attribute and no base. It replaced
		// the C5 plan's flag and break seconds (2026-11-25), `cannot_be_targeted_while_moving` and
		// `cannot_be_targeted_broken_seconds`; its evasion is an ordinary `evasion` row under `while_moving`.
		TEXT("cannot_be_targeted_beyond_metres_while_moving"),
		// Issue #2787, the owner's rulings of 2026-11-20: what raised a count cap
		// lowers the reserve instead. The percent LESS one minion, gadget or trap
		// reserves, a negative row being that many percent more, read with the
		// kind's tags by UCataclysmCommand::ReserveFor. No gameplay attribute and no
		// base: a negative figure would be floored at nought in the combat set.
		TEXT("minion_reserve_percent_less"),
		// AND THE FERVOUR ADDED AFTER IT, Hive Mind's "reserve 10 more fervour than they normally would" (the owner's
		// Ritualist tree edit of 2026-12-20), read by UCataclysmCommand::ReserveFor after every reduction.
		TEXT("minion_reserve_added"),
		// Dominion's flag (the same edit): above nought, a follower's death takes the nearest enemy, read by
		// UCataclysmCommand::TakeTheNearestOnAFollowersDeath from the death hook.
		TEXT("minion_death_takes_nearest_enemy"),
		// AND AN AURA'S MANA RESERVE, ruled 2026-11-27 under the owner's choice "Reserve, don't drain": the flat mana
		// off each aura, the summed percent LESS (a negative row being that many percent more), and the "more" bucket,
		// each read with the aura's tags by UCataclysmCommand::ManaReserveFor, all three on a PERCENTAGE of maximum mana
		// since 2026-12-21 (issue #3021). No gameplay attribute and no base, so a negative figure survives, as
		// minion_reserve_percent_less's does.
		TEXT("mana_reserve_reduction"),
		TEXT("mana_reserve_percent_less"),
		TEXT("mana_reserve"),
		// Traps layer 4, ruled 2026-10-21 (F1 to F9), for "Triggered traps have a
		// 25%-50% chance to reset and rearm after 3 seconds instead of being
		// consumed", "Traps deal
		// 100%-200% increased damage to the first enemy that triggers them",
		// "Traps deal bonus damage equal to 5%-10% of the triggering enemy's
		// maximum HP" and "Traps deal 30%-50% of their damage as a DoT over 3
		// seconds to triggered enemies": the rearm chance, the increase on the
		// triggering enemy, the share of its maximum health and the share laid
		// over time, all read off the player with `Type.Trap` by
		// ACataclysmMinion::SkillTrapRearmChanceFor, SkillTrapIncreaseOnItsEnemyFor,
		// SkillTrapShareOfItsEnemysHealthFor and SkillTrapShareAsDamageOverTimeFor.
		// No gameplay attribute and no base.
		TEXT("trap_rearm_chance"),
		TEXT("trap_damage_to_triggering_enemy"),
		TEXT("trap_triggering_enemy_max_health_damage"),
		TEXT("trap_damage_over_time_share"),
		// Traps layer 6, ruled 2026-10-22 (J7, J8), for "When a trap triggers, all
		// enemies within 4-6 meters are pulled toward the blast center": the radius
		// in metres every living enemy within is pulled to 1 m of the trap before its
		// cast, read off the player with `Type.Trap` by
		// ACataclysmMinion::SkillTrapPullRadiusCmFor. No gameplay attribute and no
		// base.
		TEXT("trap_pull_radius"),
		// "This weapon has 2-4 damage types", ruled 2026-10-25 (Q-D5): how many
		// damage types the weapon its enchantment is drawn on holds, read off the
		// ITEM's drawn enchantments by UCataclysmDropRoll::DamageTypesCarriedBy
		// when it drops, and not off any character. Flat, a whole number. Here
		// only so its row is not refused; nothing reads it on the wearer. No
		// gameplay attribute and no base.
		TEXT("damage_types_carried"),
		// "Sockets on this equipment fit any gem type" and "Gems in this equipment are 50% less effective", issue #46
		// slice G10, ruled 2026-11-22: whether a piece's sockets take any gem, and how effective the gems in it are, each
		// read off that PIECE's own drawn enchantments by UCataclysmGems::FitsAnyGem and
		// UCataclysmGems::SocketedGemEffectOf, as damage_types_carried is read, and not off any character. Here only so
		// their rows are not refused; nothing reads them on the wearer. No gameplay attribute and no base.
		TEXT("socket_fits_any_gem"),
		TEXT("socketed_gem_effect"),
		// The Ritualist's demonic tree rework of 2026-11-24, each read off the commander with no tags. Open Channel's
		// imps beyond the first that a cursed death raises, read by UCataclysmRisenImps::RiseOnDeath; and Warded
		// Flesh's share of the maximum energy shield regained when a minion dies, read by
		// UCataclysmRegeneration::GiveShieldOnMinionDeath. Flat. No gameplay attribute and no base.
		TEXT("curse_death_extra_imps"),
		TEXT("energy_shield_on_minion_death_percent"),
		// And one more of the same rework, read off the summoner with no tags: Rekindled's seconds between two
		// lifetimes renewed, read by ACataclysmMinion::RenewLifetimeIfRekindled when a minion's time runs out, above
		// nought meaning the keystone is held. Flat. No gameplay attribute and no base. (The Swarm's flag stood here
		// until the owner's Ritualist tree edit of 2026-12-20 replaced The Swarm with The Maddening Swarm.)
		TEXT("minion_lifetime_renewed_every_seconds"),
		// THE RAVAGER TREE REWORK OF 2026-11-24, six stats its rows grant and code
		// reads by name. None has a gameplay attribute or a base.
		// Ironhide's second row, a flag read on the defender at the armour step
		// of UCataclysmDamageCalculation::Resolve: Overwhelm takes half as much
		// from its armour.
		TEXT("armor_overwhelm_halved"),
		// Thronged, 2026-12-22: the flag that the Ultimate's cooldown stands still,
		// and the seconds taken off it each second, whose row is scaled by the
		// enemies within 4 metres. Both read in
		// UCataclysmAbilitySystemComponent::StepUltimateCooldown.
		TEXT("ultimate_cooldown_stands_still"),
		TEXT("ultimate_cooldown_taken_off_per_second"),
		// Never Lets Go, how near an enemy with the character's Cripple is
		// dragged from, read in UCataclysmNeverLetsGo::Step.
		TEXT("enemies_with_your_cripple_dragged_within_metres"),
		// Long Hold, 2026-12-22: the share of a hit held back, how near an enemy
		// must be, the most that is held, the seconds the rest is taken over and
		// what a kill removes. All read in UCataclysmAbilitySystemComponent, from
		// DamageThatWouldBeHeldBack on.
		TEXT("damage_held_while_enemies_near_percent"),
		TEXT("damage_held_within_metres"),
		TEXT("damage_held_most_health_percent"),
		TEXT("damage_held_released_seconds"),
		TEXT("damage_held_removed_on_kill_health_percent"),
		// Stoked, seconds added to the grace before Fervour decays, read in
		// UCataclysmFervour::DecayStep.
		TEXT("fervour_decay_grace_seconds"),
		// Second Wind, the share of maximum health restored when Fervour becomes
		// full, read by UCataclysmFervour::RestoreHealthOnFervourFull from
		// ACataclysmPlayerCharacter::OnClassResourceChanged.
		TEXT("health_restored_on_fervour_full"),
		// Relentless, a flag by which nothing lowers attack speed, read by
		// UCataclysmBasicAttack::AttackSpeedAfterSlows for both attack speed
		// readers.
		TEXT("attack_speed_reduction_suppressed"),
		// Deeper Hurt, the radius within which a Cripple or a Weaken the holder
		// applied passes on when its carrier dies, read by
		// UCataclysmDebuffs::PassCrippleAndWeakenOnDeath from the enemy's death.
		TEXT("cripple_and_weaken_spread_on_death_metres"),
		// THE DEATH CLASSES' KILL GENERATOR, 2026-11-24. Fervour a kill pays, asked by
		// UCataclysmFervour::GainOnOwnKill with the slain creature as the target, so
		// a row can be tiered by its rarity rung; the decay after the last kill, a
		// rate asked by UCataclysmFervour::KillDecayStep; and that decay's grace,
		// asked at the kill by UCataclysmFervour::NoteOwnKill with the slain
		// creature as the target. None has a gameplay attribute: each is read only
		// through the pipeline, at the moment it is needed.
		TEXT("fervour_per_kill"),
		TEXT("fervour_kill_decay_per_second"),
		TEXT("fervour_kill_decay_grace_seconds"),
		// THE SINGULARITY'S GENERATOR, 2026-12-21, the same way: Fervour a move of an enemy pays, asked by
		// UCataclysmFervour::GainOnEnemyMoved with that enemy as the target; the decay without one, and its grace, both
		// asked by UCataclysmFervour::MoveDecayStep.
		TEXT("fervour_per_enemy_moved"),
		TEXT("fervour_move_decay_per_second"),
		TEXT("fervour_move_decay_grace_seconds"),
		// THE MAW'S, 2026-12-22: its eating limit in per cent and its reach in metres, asked by UCataclysmEating with the
		// enemy struck as the target; Fervour for each enemy eaten, asked by UCataclysmFervour::GainOnEnemyEaten the same
		// way; and hunger's rate, asked by UCataclysmFervour::HungerStep. No attribute and no base.
		TEXT("eating_limit_percent"),
		TEXT("eating_reach_metres"),
		TEXT("fervour_per_enemy_eaten"),
		TEXT("fervour_hunger_decay_per_second"),
		// AND ITS BELLY, 2026-12-22, all asked by UCataclysmBelly: how long a meal stays and how many an enemy eaten becomes
		// (with that enemy as the target), how near an enemy must be for their time to run, what a meal digested deals
		// around the character, and whether digesting counts twice. No attribute and no base.
		TEXT("meal_seconds"),
		TEXT("meals_per_enemy_eaten"),
		TEXT("meal_time_runs_near_enemies_metres"),
		TEXT("weapon_damage_per_meal_digested"),
		TEXT("meals_digest_twice"),
		// AND ITS CHOICES: Drawn Breath, Spit It Out, First Bite, Everything at Once, Jaws of the Abyss and All of It, all asked
		// by UCataclysmBelly; and Ouroboros, asked by UCataclysmFervour::HungerStep.
		TEXT("prey_drawn_metres_per_second"),
		TEXT("weapon_damage_of_a_meal_spat_by_heavy"),
		TEXT("eating_reach_on_an_empty_belly_metres"),
		TEXT("ultimate_digests_every_meal"),
		TEXT("eats_without_a_hit_within_metres"),
		TEXT("weapon_damage_of_each_meal_of_a_full_belly"),
		TEXT("hunger_takes_health_percent_per_second"),
		// AND ITS OTHER KEYSTONES AND CHOICES, 2026-12-22, all asked by UCataclysmMawPrey: Long Tongue, Carrion, Five Courses, Iron
		// Stomach, Bite Through, Gnaw, They Watched, Jaws First, Lean, Eat the Hand, Something in the Way, Mouth in the Ground,
		// Bite Off More and Swallowed Pain. No attribute and no base.
		TEXT("pulled_enemies_are_eaten_seconds"),
		TEXT("eats_the_dead_within_metres"),
		TEXT("enemies_eaten_per_skills_ready"),
		TEXT("eating_removes_oldest_debuff_seconds"),
		TEXT("boss_health_percent_per_bite"),
		TEXT("gnaw_percent_of_maximum_health"),
		TEXT("eating_an_elite_holds_others_seconds"),
		TEXT("eats_where_a_move_ends_within_metres"),
		TEXT("walks_through_enemies"),
		TEXT("eats_who_hits_within_metres"),
		TEXT("meal_stops_a_large_hit_every_seconds"),
		TEXT("area_skills_open_mouths_seconds"),
		TEXT("full_fervour_bite_weapon_damage"),
		TEXT("hit_damage_swallowed_percent"),
		// AND THE CHANCE TO EAT A DROPPED PIECE OF GEAR, asked by UCataclysmMawGear::ChancePercent (step 4). No base.
		TEXT("eats_dropped_gear_percent"),
		// THE SINGULARITY'S KEYSTONE A CROWD OF ONE, a switch: a Boss, and an enemy with nobody within 4 metres, counts as having four
		// other enemies near it. Asked by UCataclysmNeighbours::CountsAsACrowd. No attribute and no base.
		TEXT("lone_enemy_counts_as_a_crowd"),
		// AND WHAT A MOVE OF AN ENEMY DOES, 2026-12-22, all of them asked by UCataclysmEnemyMoves: Pulled Short's Fervour,
		// Spent Distance's and Crushed Together's percent of weapon damage, Heavy Landing's seconds, Mutual Attraction's and
		// Infall's metres, Long Horizon's percent, Dense Matter's switch, Inversion's switch and percent, and Heaviest
		// Body's switch. No attribute and no base.
		TEXT("fervour_on_a_move_falling_short"),
		TEXT("weapon_damage_per_metre_a_move_falls_short"),
		TEXT("weapon_damage_per_neighbour_of_a_moved_enemy"),
		TEXT("long_moves_knock_down_seconds"),
		TEXT("hit_pulls_neighbours_metres"),
		TEXT("kill_pulls_enemies_within_metres"),
		TEXT("moved_enemies_slowed_percent"),
		TEXT("cannot_be_moved"),
		TEXT("pulls_push_away"),
		TEXT("weapon_damage_when_pushed_into_a_wall_or_an_enemy"),
		TEXT("pulls_go_to_the_strongest"),
		// AND ITS STARTING NODE'S PULL of each enemy the basic attack hits, in metres (2026-12-22), asked there too with the
		// hit's tags. No attribute and no base.
		TEXT("hit_pulls_the_struck_metres"),
		// THE SINGULARITY'S TREE, STAGE 3 (2026-12-22): how an area skill strikes, all asked by `UCataclysmAreaStrikes`:
		// Collapsing Star, Lasting Pull, Binary, Black Star, Satellite and Fixed Star.
		TEXT("area_skill_more_per_fervour_of_a_full_bar"),
		TEXT("area_skills_keep_drawing_metres_per_second"),
		TEXT("area_skills_second_centre_within_metres"),
		TEXT("area_skills_half_as_wide"),
		TEXT("aimed_area_skills_circle_you_percent"),
		TEXT("standing_still_draws_metres_per_second"),
		// AND WHAT THE ENEMIES NEAR A STRUCK ONE TAKE, the same stage: One Body, Shared Burden, Slow Crush, Quick in the Press,
		// Pressed Too Close and Common Fate, all asked by `UCataclysmNeighbourHits`; Freefall by `UCataclysmFreefall`, Orbit by
		// `UCataclysmOrbit`, and Lens by `ACataclysmProjectile::Fire`.
		TEXT("hits_pass_on_to_neighbours"),
		TEXT("lone_hit_shared_with_neighbours_percent"),
		TEXT("hit_crushes_percent_per_neighbour"),
		TEXT("hit_shortens_other_cooldowns_percent_per_neighbour"),
		TEXT("enemy_hits_stray_percent_per_neighbour"),
		TEXT("controls_pass_on_to_neighbours"),
		TEXT("melee_attack_moves_to_nearest_metres"),
		TEXT("caught_projectiles_deal_weapon_percent"),
		TEXT("projectiles_seek_the_crowd_metres"),
		// THE AVATAR OF MADNESS' TREE, STEP 1 (2026-12-22): what its first node, Broken Mind, Whose Kill and its small nodes say of
		// madness, fear and the blows of enemies on each other, all asked by `UCataclysmMadness`.
		TEXT("fervour_per_enemy_maddened"),
		TEXT("fervour_per_blow_between_enemies"),
		TEXT("fervour_lost_per_enemy_hit"),
		TEXT("killing_hit_maddens_nearest_within_metres"),
		TEXT("madness_chance_on_critical_strikes"),
		TEXT("mana_restored_per_enemy_maddened_percent"),
		TEXT("health_restored_per_blow_between_enemies_percent"),
		TEXT("fervour_per_death_by_an_enemys_blow"),
		TEXT("enemy_blow_damage"),
		TEXT("enemy_blow_weapon_percent"),
		TEXT("mad_enemy_attack_speed"),
		TEXT("mad_enemy_damage_taken"),
		TEXT("boss_gains_madness_stacks"),
		TEXT("blows_between_enemies_are_your_kills"),
		// AND STEP 2: what follows a mad enemy's blow, and whom a mad enemy attacks.
		TEXT("madness_end_returns_damage_percent"),
		TEXT("mad_blow_draws_enemies_within_metres"),
		TEXT("mad_enemies_do_not_attack_you"),
		TEXT("mad_blow_madness_chance"),
		TEXT("mad_enemies_attack_your_last_hit_within_metres"),
		TEXT("mad_blow_also_strikes_near_percent"),
		TEXT("mad_enemies_strike_themselves"),
		// AND STEP 3: madness that spreads, and madness that needs no roll.
		TEXT("madness_at_full_fervour_also_maddens_nearest"),
		TEXT("mad_enemy_death_maddens_nearest_within_metres"),
		TEXT("hit_on_a_mad_enemy_hurts_the_others_percent"),
		TEXT("strongest_enemy_goes_mad_every_seconds"),
		TEXT("enemy_that_hits_you_goes_mad_every_seconds"),
		TEXT("first_hit_maddens_the_strongest"),
		TEXT("hit_maddens_the_strongest_every_seconds"),
		TEXT("madness_takes_a_second_enemy_within_metres"),
		TEXT("madness_passes_on_within_metres"),
		TEXT("madness_stacks_for_every_enemy_needed"),
		// AND STEP 4: fear, and how madness shows.
		TEXT("frightened_enemy_frightens_others_within_metres"),
		TEXT("critical_strike_on_a_mad_enemy_frightens_for_seconds"),
		TEXT("hit_turns_fear_into_madness"),
		TEXT("movement_skill_frightens_for_seconds"),
		TEXT("full_fervour_falls_per_second"),
		TEXT("frightens_instead_of_maddening_weapon_percent"),
		TEXT("unnoticed_near_a_mad_enemy_after_seconds"),
		// THE SOUL COLLECTOR'S SIPHON, the Death trees' slice C2 (2026-11-25):
		// its radius, the cut to what a member deals, its slow, the linger after
		// leaving, and the three paid once a second (Drain's damage, Necrotic
		// Siphon's chance, Life Siphon's health). Each
		// is asked by FCataclysmSiphon on the regeneration step, through the
		// pipeline, and none has a gameplay attribute.
		TEXT("siphon_radius_metres"),
		TEXT("siphon_enemies_deal_less_percent"),
		TEXT("siphon_enemy_slow_percent"),
		TEXT("siphon_linger_seconds"),
		TEXT("siphon_drain_weapon_percent"),
		TEXT("siphon_necrosis_chance"),
		TEXT("siphon_life_percent"),
		// THE DEATH FINISH SLICE A (2026-11-26): Soul Fuel's and Deeper Draw's most Fervour a skill spends, and Soul
		// Fuel's increased damage for each Fervour it spent, both read by UCataclysmSkillTemplate::CommitAndBegin with
		// the skill's tags; Pyre's increased area for every 5 Fervour a use spent, read by
		// UCataclysmSkillTemplate::AreaOfEffectMultiplier; and Spirit Volley's percent of weapon damage a spirit deals,
		// read by UCataclysmFervour::LooseSpiritVolley at a kill. No attribute and no base.
		TEXT("skill_fervour_spend"),
		TEXT("damage_per_skill_fervour_spent"),
		TEXT("area_of_effect_per_five_fervour_spent"),
		TEXT("spirit_volley_weapon_percent"),
		// The Death trees' slice C3b: Bound Offering's share of a reserve held that counts as Fervour spent, read by
		// UCataclysmCommand::HoldReserve with the making skill's tags. No gameplay attribute and no base.
		TEXT("reserved_fervour_spent_percent"),
		// The Death trees' slice C3c: Cinders Kept's share of a spend returned later, read by
		// UCataclysmAbilitySystemComponent::NoteFervourSpent; and Borrowed Step's Fervour for a movement skill on
		// cooldown, read by UCataclysmGameplayAbility::FervourToUseOnCooldown, whose second row is negative. No attribute
		// and no base.
		TEXT("fervour_spent_returned_percent"),
		// The Soul Collector tree's slice 3 (2026-12-20): Unspent's chance to regain a whole spend, read by
		// UCataclysmAbilitySystemComponent::NoteFervourSpent, and Wearer of the Dead's Fervour gate, read by
		// UCataclysmAbilitySystemComponent::HoldsTheFervourToWearModifiers. No attribute and no base.
		TEXT("fervour_spent_regained_chance_percent"),
		TEXT("wear_modifiers_above_fervour_points"),
		// The Soul Collector tree's slice 8a (2026-12-20): Phylactery's percent off the three maxima after its revival,
		// read by ACataclysmDungeonGameMode::RevivePlayerThroughPhylactery. It replaces slice C3c's
		// fervour_lethal_save_every_seconds, deleted with that save. No attribute and no base.
		TEXT("revive_at_full_fervour_maximums_less_percent"),
		// The Soul Collector tree's slice 8b (2026-12-20): Spent Souls Rise's husks for each whole 10 Fervour spent,
		// read by UCataclysmAbilitySystemComponent::NoteFervourSpent. No attribute and no base.
		TEXT("husks_per_ten_fervour_spent"),
		TEXT("movement_on_cooldown_fervour_cost"),
		// The Death trees' slice C3d: Generous Count's reduction of every Fervour threshold, read with no reading while
		// the conditions are filled, a share of each figure since the Soul Collector tree's slice 4; and the fourth vow's
		// faster cooldown recovery, asked on the regeneration step. No attribute and no base.
		TEXT("fervour_threshold_reduction_percent"),
		// The Soul Collector tree's slice 4 (2026-12-20): Last Breath's share of current health a kill restores, read by
		// `UCataclysmFervour::RestoreHealthOnKillAtNoCost`; and Tolling Count's spirits' percent of weapon damage, read on
		// the regeneration step. No attribute and no base.
		TEXT("health_restored_on_kill_of_current_percent"),
		TEXT("fervour_threshold_spirit_weapon_percent"),
		// The Soul Collector tree's slice 7 (2026-12-20): Soul Barrage's percent of the Fervour held a projectile skill's use
		// spends, read by `UCataclysmSkillTemplate::SpendSoulBarrage`. No attribute and no base.
		TEXT("projectile_skill_fervour_spend_percent"),
		// The Soul Collector tree's slice 5 (2026-12-20): Full Lantern's amount added to each attribute while the
		// Fervour bar is full, read where the stat line is built, and Reap Again's Fervour spent to reset an Ultimate's
		// cooldown, read by `UCataclysmSkillTemplate::SpendReapAgain`. No attribute and no base.
		TEXT("attributes_at_full_fervour"),
		TEXT("ultimate_cooldown_reset_fervour_cost"),
		TEXT("cooldowns_recover_faster_percent"),
		// The Death trees' slice C3e: Chained Souls' share of what followers hold back counted as Fervour held, read with
		// no reading while the conditions are filled. No attribute and no base.
		TEXT("reserved_fervour_counts_as_held_percent"),
		// The Shadow's Clean Kill: the share of maximum health a kill by a critical strike restores, read by
		// UCataclysmFervour::RestoreHealthOnCriticalKill. No attribute and no base.
		TEXT("health_restored_on_critical_kill"),
		// And the Death trees' slice C6c: the floor the kill decay stops at (the War Fervour's decay reads it), the
		// seconds of Overflow's window, and the seconds a chain of kills is lengthened by. Read by UCataclysmFervour,
		// UCataclysmWarFervour and UCataclysmAbilitySystemComponent. No attribute and no base.
		TEXT("fervour_decay_floor_percent"),
		TEXT("fervour_overflow_attack_speed_seconds"),
		TEXT("kill_chain_seconds"),
		// And the Necromancer's Shared Leech, the Death trees' slice C6d2: the per cent of a minion's damage its
		// commander leeches as health. Read by UCataclysmLeech::NoteMinionHit. No attribute and no base.
		TEXT("minion_damage_leeched_to_you_percent"),
		// And its Eternal Army: the per cent of the commander's health above which a follower does not die. Read by
		// UCataclysmVitalAttributeSet::NotifyIfHealthReachedZero. No attribute and no base.
		TEXT("minion_cannot_die_above_health_percent"),
		// And the Necromancer's army, the Death line's finishing slice B (2026-11-26): Reforged's heal, Master's Edge's
		// share of the commander's critical strike, Will Not Stay Down's chance, Mending Dead's regeneration, Bone Lord's
		// extra raises, Carrion Host's and Harvest of the Host's chance, Second Death's flag, The Restless Dead's chance,
		// Grave Swap's flag, Lich Form's husk window, Shared Flesh's flag, Lone Revenant's flag, the reserve's "more"
		// bucket and Rise Together's chance. Each read by UCataclysmNecromancerArmy (CataclysmNecromancerArmy.cpp), the last by
		// UCataclysmCommand::ReserveFor through it. No attribute and no base.
		TEXT("summon_without_room_heals_permanent_percent"),
		TEXT("minion_crit_share_of_yours_percent"),
		TEXT("minion_rises_again_chance"),
		TEXT("minion_health_regen_percent_per_second"),
		// And the minion life regeneration affix (2026-12-19): every ten seconds, added to Mending Dead's as a tenth.
		TEXT("minion_health_regen_percent_per_ten_seconds"),
		TEXT("summon_raises_more_permanent_minions"),
		TEXT("permanent_minion_kill_rises_as_husk_chance"),
		TEXT("minion_death_rises_as_husk"),
		TEXT("kill_rises_as_skeleton_chance"),
		TEXT("movement_swaps_with_minion"),
		TEXT("skills_raise_husks_seconds_after_resource_full"),
		TEXT("damage_taken_split_with_minions"),
		TEXT("lone_revenant_held"),
		TEXT("minion_reserve"),
		// And a borrowed Relentless's flag (2026-12-16), read by UCataclysmRegeneration::WornRelentlessRatePerSecond:
		// the share of maximum health is the creature's constant, so the row holds no rate. No attribute and no base.
		TEXT("relentless_regeneration_held"),
		// And Flesh Oath's share (the owner's Bulwark tree edit, 2026-12-21), read by
		// UCataclysmRegeneration::MitigationRegenerationRatePerSecond. No attribute and no base.
		TEXT("regeneration_of_mitigated_from_hits"),
		// And Rise Together's chance, rolled once for each permanent minion a summon raises, a stat of its own by the
		// coordinating session's ruling of 2026-11-26 (Teeming Grave's, rolled once a use, is another).
		TEXT("permanent_minion_raises_a_second_chance"),
		// And the Shadow's Deathmark and Two Marks, the Death trees' slice C6e: how many enemies a character marks.
		// Read by UCataclysmAbilitySystemComponent::MaintainShadowMarks. No attribute and no base.
		TEXT("death_marks_held"),
		// And its Hollow Step: a movement skill that passes through enemies and hits each one. Read by
		// UCataclysmMovementSkill::PassesThroughEnemies. No attribute and no base.
		TEXT("movement_passes_through_enemies"),
		// And the degrees a walked charge may turn toward the aim after it sets out, in all: "Your Shield Charge turns
		// to follow your aim as it runs, up to 90 degrees in all" (WAR-SHD-M-6, issue #3119). Read by
		// UCataclysmMovementSkill::BeginAdvance through WornRowStat, with the skill's tags. No attribute and no base.
		TEXT("charge_turn_degrees"),
		// And whether a walked charge walks back to where it began once it stops: "Your Wraithwalk drifts back to where
		// it began once it stops, passing through everything again" (DTH-STF-M-5, accepted 2026-12-14). Read by
		// UCataclysmMovementSkill::DriftsBack through WornRowStat, with the skill's tags. No attribute and no base.
		TEXT("movement_drifts_back"),
		// And the seconds in which a leap may be pressed again to leap back to where it began: "Within 6 seconds you may
		// cast Open Grave again to leap back to where you started, leaving the pit behind" (DTH-GAX-M-5, accepted
		// 2026-12-14). Read by UCataclysmMovementSkill::ReturnsWithinSeconds through WornRowStat, with the skill's tags.
		// No attribute and no base.
		TEXT("movement_returns_within_seconds"),
		// And whether a leap goes away from the aim and strikes round where it left: "Parting Shot leaps backward, away
		// from where you aim, and looses its bolt at the nearest enemy to where you left" (DTH-XB-M-3, accepted
		// 2026-12-14). Read by UCataclysmMovementSkill::LeapsBackward through WornRowStat, with the skill's tags. No
		// attribute and no base.
		TEXT("movement_leaps_backward"),
		// And how many rushes one held press of an instant charge makes, and how far each goes: "Hold Severing Rush to
		// rush 3 times in a row, each 6 meters toward where you aim" (DTH-FST-M-1, accepted 2026-12-14). Read by
		// UCataclysmMovementSkill::RushesWhileHeld and RushCm through WornRowStat, with the skill's tags. No attribute.
		TEXT("movement_rushes_while_held"),
		TEXT("movement_rush_metres"),
		// And the slice's Guard the Master (since slice M3 of the minion threat build, 2026-12-09: blows on the player
		// build double threat in its minion threat table; read by UCataclysmMinionThreat::NoteBlow), Lethal Dose (the share of
		// the critical strike multiplier's increases a crit's Poison or Bleed takes) and Interpose (the chance a hit
		// is taken by a minion). Read by UCataclysmMinionThreat, UCataclysmAilments and UCataclysmVitalAttributeSet. No
		// attribute and no base.
		TEXT("blows_on_you_build_double_minion_threat"),
		TEXT("crit_multiplier_increases_to_poison_and_bleed_percent"),
		TEXT("interpose_chance"),
		// THE NECROMANCER'S DETONATIONS, the finishing of the Death Cataclysm, slice C (2026-11-26), each read by
		// UCataclysmDetonation at the detonation, the release, the lifespan's end or the blow it names: Lit Fuse, Made
		// Room's flag and its two increases, Lingering Rot's seconds and share, Ripened's chance, Mass Grave's share and
		// radius, Last Breath's multiple, and Living Bombs' flag, husk chance and husk seconds. No attribute and no base.
		TEXT("weapon_skills_detonate_own_minions"),
		TEXT("minion_detonates_when_released"),
		TEXT("minion_detonation_damage"),
		TEXT("minion_detonation_area"),
		TEXT("minion_detonation_rot_seconds"),
		TEXT("minion_detonation_rot_percent"),
		TEXT("minion_explodes_at_lifespan_end_chance"),
		TEXT("minion_detonation_spreads_percent"),
		TEXT("minion_detonation_spread_radius_metres"),
		TEXT("fervour_on_minion_detonated_reserve_multiple"),
		TEXT("minions_detonate_on_contact"),
		TEXT("minion_detonation_raises_husk_chance"),
		TEXT("minion_detonation_husk_seconds"),
		// And Teeming Grave's chance of one more minion raised, rolled once a use (the coordinating session's ruling at the
		// bundle's assembly, 2026-11-26; Rise Together has a stat of its own). Read by
		// UCataclysmSummonSkill::RaiseOneMoreIfRolled. No attribute and no base.
		TEXT("minion_extra_raise_chance"),
		// And the Horde Ascendant's reach and share, read by UCataclysmHordeAscendant::EveryFollowerNearCasts at each
		// skill use. No attribute and no base.
		TEXT("minions_cast_your_skills_within_metres"),
		TEXT("minion_skill_copy_damage_percent"),
		// And the Shadow's four remaining vow options and its Ever Moving, the Death line's finishing slice E (2026-11-26):
		// Afterimage's flag, Shadow Clone's count and seconds, Shadow Step's metres and Flurry of the Dead's extra strikes,
		// read by UCataclysmShadowImages; Ever Moving's share of evasion against area damage, read by
		// UCataclysmDamageCalculation::Resolve. No attribute and no base.
		TEXT("afterimage_repeats_your_next_attack"),
		TEXT("shadow_clone_every_elite_kills"),
		TEXT("shadow_clone_seconds"),
		TEXT("movement_targets_an_enemy_within_metres"),
		TEXT("hits_strike_again"),
		TEXT("evasion_against_area_percent"),
		// THE WAR CLASSES' FERVOUR, slice C of plan_death_and_war.md, 2026-11-24, each read by its own function in
		// FCataclysmWarFervour (CataclysmWarFervour.cpp) at its event's own site. The Bulwark's: Fervour per hit taken
		// (UCataclysmVitalAttributeSet, a landed blow that is not a tick) and per block.
		TEXT("fervour_per_hit_taken"),
		TEXT("fervour_per_block"),
		// The Fervour a landed critical strike pays: the Shadow's starting node and Telling Blows (the Death trees' slice
		// C4d1) and the Berserker's (the War line), read once, by UCataclysmFervour::GainOnCriticalStrike, against the
		// character struck and with the blow's skill tags (Battle Lust's rows are melee-only). One reader since the
		// bundle 3 merge. No attribute and no base.
		TEXT("fervour_per_critical_strike"),
		// And the Shadow's Patient Blade and Death by Inches, the Death trees' slice C4d2: the seconds between Boss tick
		// payments, and every how many hits on a Boss count as a kill. Read by UCataclysmFervour against the Boss. No
		// attribute and no base.
		TEXT("boss_ticks_pay_a_kill_every_seconds"),
		TEXT("boss_hits_counted_as_a_kill_every"),
		// And the switch that makes a follower's kill this character's, the Death trees' slice C4b2, granted by the
		// Soul Collector's starting node since issue #2951. Read by UCataclysmFervour. No attribute and no base.
		TEXT("follower_kills_count_as_yours"),
		// And the Soul Collector's Death Made Flesh, issue #2951 (2026-11-27): the switch that takes the Fervour held out
		// of the character's damage. Read by UCataclysmAbilitySystemComponent::CurrentConditions. No attribute, no base.
		TEXT("fervour_held_adds_no_damage"),
		// And the Soul Collector's Passed On, the Death trees' slice C4c1: the radius a passive node's overkill explosion
		// reaches. Read by UCataclysmAbilitySystemComponent::ActOnEvent. No attribute and no base.
		TEXT("overkill_explosion_radius_metres"),
		// The Saboteur's: Fervour per skill trap placed (ACataclysmMinion::PlaceSkillTrap, and a War machine that is a
		// trap), per gadget placed (ACataclysmMinion::PlaceSkillGadget, and every other War machine), per skill trap
		// triggered (ACataclysmMinion::TriggerSkillTrap) and per landed blow of one of its devices
		// (ACataclysmMinion::AttackTarget and UCataclysmSkillEffects::ApplyHit, at their deployable_hit).
		TEXT("fervour_per_trap_placed"),
		TEXT("fervour_per_gadget_placed"),
		TEXT("fervour_per_trap_triggered"),
		TEXT("fervour_per_device_hit"),
		// The Bulwark's and the Berserker's decay, Fervour a second once out of combat, read by
		// FCataclysmWarFervour::OutOfCombatDecayStep from ACataclysmCharacterBase::RegenerationStep.
		TEXT("fervour_decay_out_of_combat_per_second"),
		// THE BERSERKER'S STATES, 2026-11-25 (`plan_death_and_war.md` slice B29). Fervour per blow the character lands
		// itself, read with the blow's skill tags in ACataclysmPlayerCharacter::OnSomethingWasHit (Frenzy's "all melee
		// hits generate 2 additional Fervour").
		TEXT("fervour_per_hit_dealt"),
		// The two flags that let a full pool begin Wrath or Frenzy, and Berserking's increased damage for each point of
		// Fervour it consumes, read by FCataclysmBerserkerStates::Judge and ::SpendBerserking.
		TEXT("wrath_on_full_fervour"),
		TEXT("frenzy_on_full_fervour"),
		TEXT("berserking_damage_per_fervour"),
		// And the War trees' two Berserking flags, engine slice E3 (2026-11-27): Berserker's Rage's half pool and Bloodied's
		// every melee hit, each read by FCataclysmBerserkerStates::SpendBerserking.
		TEXT("berserking_spends_half"),
		TEXT("berserking_on_every_melee_hit"),
		// And Hair Trigger's chance past 100% to multiplier, read where a hit is priced (UCataclysmVitalAttributeSet).
		TEXT("crit_chance_past_cap_to_multiplier"),
		// And Eye of the Storm's block floor, read at the block step (UCataclysmDamageCalculation), and The Last
		// Bastion's three figures, read where a lethal blow is saved (UCataclysmVitalAttributeSet). War trees E3.
		TEXT("block_chance_floor"),
		TEXT("blocked_lethal_hit_survived_every_seconds"),
		TEXT("damage_immunity_after_blocked_lethal_hit_seconds"),
		TEXT("fervour_on_blocked_lethal_hit_survived"),
		// And Grinding Advance's 5-point flag, read by UCataclysmAbilitySystemComponent::CombatSecondsHeld. War trees E3.
		TEXT("combat_seconds_fall_slower"),
		// And Glass Cannon's critical resistance penetration, asked where a hit is priced. War trees E2.
		TEXT("critical_penetration"),
		// And Blood for Blood's share, read by UCataclysmAbilitySystemComponent::ReflectBloodForBlood. 2026-11-27.
		TEXT("blood_for_blood_reflect_percent"),
		// And the window 2 gadget stats, read off the summoner by ACataclysmMinion (2026-11-28).
		TEXT("gadget_empower_cost_less"),
		// And Steady Power's extra reserve on each gadget placed, read by ACataclysmMinion::HoldGadgetExtraReserve (the
		// Saboteur rework's slice (b), 2026-12-03).
		TEXT("gadget_extra_reserve"),
		TEXT("gadget_empower_free_every_seconds"),
		TEXT("gadget_survives_lethal_once"),
		TEXT("gadget_regen_percent_above_half"),
		TEXT("gadget_ignore_hit_chance"),
		TEXT("coordinated_strike_all_gadgets"),
		TEXT("gadget_power_surge"),
		// AND MECHANICAL FAMILIAR'S AND THE ARMY OF ONE'S, read off the summoner by ACataclysmMinion too (the Saboteur tree
		// edit, 2026-12-21).
		TEXT("gadgets_evade_with_your_evasion"),
		TEXT("strike_with_gadgets_percent"),
		// AND COMBAT ENGINEER'S FLAG, read there as well, and FIELD ENGINEER'S, read by
		// UCataclysmAbilitySystemComponent::MayBeginBesideAnother as a gadget skill's key is pressed.
		TEXT("gadget_shots_pass_through_walls"),
		TEXT("gadget_skills_never_wait"),
		// AND HOW LONG THE BURNING PATCH OF A TRAP THAT WENT OFF STAYS, read with the cast's tags by
		// UCataclysmSkillTemplate::LeaveTheTrapsBurningPatch (Volatile Mixture, the same edit).
		TEXT("trap_burning_patch_seconds"),
		TEXT("trap_copy_on_place_chance"),
		TEXT("trap_reuse_fervour_cost"),
		TEXT("trap_reuse_fervour_cost_less"),
		TEXT("trap_reuse_more_percent"),
		TEXT("trap_most_active"),
		// AND OVERWHELMING PRESENCE'S, read by ACataclysmMinion::RoomForTraps (the Saboteur tree edit, 2026-12-21).
		TEXT("trap_replaces_oldest_more_percent"),
		TEXT("trap_first_trigger_stun_seconds"),
		TEXT("trap_last_surprise"),
		TEXT("trap_unreserved_drain_per_second"),
		// Fervour taken a second by any row granting it, read by FCataclysmBerserkerStates::DrainStep from
		// ACataclysmCharacterBase::RegenerationStep.
		TEXT("fervour_drain_per_second"),
		// THE FERVOUR SPENDS, 2026-11-25, each read by FCataclysmWarFervour: Iron Will's cost for a negated block
		// (SpendOnNegatedBlock, at the block's announcement), Undying's health for each 10 Fervour spent on a lethal
		// blow (SpendAllOnLethalBlow, in the vital attribute set's saves), Cleave's cost and gain for each extra enemy
		// (TradeForEnemiesStruckTogether, at the start of an attack), and Blood Tithe's loss and its step of health
		// regenerated (LoseForRegeneration, in UCataclysmRegeneration::TopUp).
		TEXT("fervour_cost_per_negated_block"),
		TEXT("health_percent_per_ten_fervour_on_lethal_blow"),
		TEXT("fervour_cost_per_extra_enemy_hit"),
		TEXT("fervour_per_extra_enemy_hit_paid"),
		TEXT("fervour_lost_to_regeneration"),
		TEXT("regeneration_per_fervour_loss"),
		// RIPOSTE, VENGEFUL DISCHARGE AND CRIMSON TIDE, 2026-11-25, each read by FCataclysmWarFervour: Riposte's share of
		// the damage blocked, its cost and its stun (RiposteOnBlock, where a block is announced); Vengeful Discharge's
		// drain, its pulse's radius and its bleed flag (RetaliationPulseDrainStep, in the regeneration step); Crimson
		// Tide's health for every 10 Fervour spent or drained (NoteFervourSpentOrDrained, at every spend and drain).
		TEXT("riposte_share_of_blocked"),
		TEXT("riposte_fervour_cost"),
		TEXT("riposte_stun_seconds_at_maximum"),
		TEXT("retaliation_pulse_drain_per_second"),
		TEXT("retaliation_pulse_radius_metres"),
		TEXT("retaliation_pulse_applies_bleed"),
		TEXT("health_percent_per_ten_fervour_spent"),
		// SKULL SPLITTER, DEATHMARK AND BLOOD PRICE, 2026-11-25, each read by FCataclysmWarFervour: Skull Splitter's percent
		// a stack, cost, cap and seconds, and Deathmark's percent, cost and seconds (SkullSplitterOnCriticalStrike and
		// DeathmarkOnCriticalStrike, at a critical strike); Blood Price's percent of the maximum and seconds
		// (ArmBloodPrice, as the pool empties).
		TEXT("crit_armor_removed_in_wrath"),
		TEXT("crit_armor_fervour_cost"),
		TEXT("crit_armor_stack_cap"),
		TEXT("crit_armor_seconds"),
		TEXT("deathmark_damage_taken_percent"),
		TEXT("deathmark_fervour_cost"),
		TEXT("deathmark_seconds"),
		TEXT("blood_price_percent_of_maximum_fervour"),
		TEXT("blood_price_seconds"),
		// THE NECROMANCER'S REMAINS, the Death finish's slice D (2026-11-26), each read by UCataclysmRemains
		// (CataclysmRemains.cpp) or UCataclysmBoneGiants (CataclysmBoneGiants.cpp) off the player with no tags, at its
		// own moment: whether a death leaves remains for this player (Bone Fuse, the Bone Colossus vow); Gravefinder's
		// reach and Bone-Bound's reserve, at a summon; Two From One's chance, at a raise; Mantle of Bone's detonation and
		// its share of maximum health, Festering's increase per ailment and Plague Pit's flag, at a weapon skill's
		// landing; Gathered Remains' longer life, as remains are left; Fallen Again's chance, at a follower's death; the
		// two vows' flags and Many Made One's reduction, at a kill. No attribute and no base.
		TEXT("remains_left"),
		TEXT("remains_raise_reach_metres"),
		TEXT("minion_on_remains_reserve_percent_less"),
		TEXT("remains_kept_on_raise_chance"),
		TEXT("weapon_skills_detonate_remains"),
		TEXT("remains_detonation_percent_of_maximum_health"),
		TEXT("remains_detonation_increased_per_ailment"),
		TEXT("detonated_remains_pass_ailments"),
		TEXT("remains_duration"),
		TEXT("minion_leaves_remains_chance"),
		TEXT("abomination_rises"),
		TEXT("abomination_kill_percent_less"),
		TEXT("bone_colossus"),
		// A SKILL'S SHAPE PARAMETERS AS ROWS CHANGE THEM, issue #3098 Part 1, each read by
		// UCataclysmShapeParamRows::ParamsFor with the skill's tags at the start of every use and wherever a reader decides
		// outside one. A number's rows apply to the figure the skill states; a word's any value above nought adds or sets the
		// word. No attribute and no base: the skill states its own. The two lists are held equal by
		// tools/tests/test_shape_param_stats_are_exempt.py.
		TEXT("shape_interval"),
		TEXT("shape_duration"),
		TEXT("shape_charge_time"),
		TEXT("shape_count"),
		TEXT("shape_max_targets"),
		TEXT("shape_returns"),
		TEXT("shape_forced_movement_pull"),
		TEXT("shape_forced_movement_drag"),
		TEXT("shape_forced_movement_launch"),
		TEXT("shape_forced_movement_knockdown"),
		TEXT("shape_forced_movement_pin"),
		TEXT("shape_immune_stun"),
		TEXT("shape_immune_knockdown"),
		TEXT("shape_immune_slow"),
		TEXT("shape_immune_displacement"),
		TEXT("shape_immune_pin"),
		TEXT("shape_immune_crowd_control"),
		TEXT("shape_on_death_spread_debuff"),
		TEXT("shape_on_death_rise"),
		TEXT("shape_on_death_release"),
		TEXT("shape_on_death_leap"),
		TEXT("shape_on_death_burst"),
		TEXT("shape_scaling_source_kill"),
		TEXT("shape_scaling_source_burning"),
		TEXT("shape_scaling_source_bleeding"),
		TEXT("shape_scaling_source_second"),
		TEXT("shape_scaling_source_meter"),
		TEXT("shape_scaling_source_hit_taken"),
		TEXT("shape_scaling_source_consume"),
		TEXT("shape_scaling_source_consumed"),
		TEXT("shape_scaling_source_bounce"),
		TEXT("shape_scaling_source_pinned"),
		TEXT("shape_scaling_source_health_missing"),
		TEXT("shape_scaling_source_fervour"),
		TEXT("shape_scaling_source_fervour_spent"),
		TEXT("shape_mode_leap"),
		TEXT("shape_mode_charge"),
		TEXT("shape_mode_blink"),
		TEXT("shape_mode_recall"),
		TEXT("shape_mode_flicker"),
		TEXT("shape_terrain_pit"),
		TEXT("shape_terrain_wall"),
		TEXT("shape_terrain_fissure"),
		TEXT("shape_terrain_thicket"),
		// "Non-critical hits cannot inflict ailments" (D2-4), a flag read by
		// CataclysmChanceRolls::HitMayInflictAilments at every place a hit of the
		// holder's applies an ailment. The new-code drawbacks' slice 5, 2026-12-18.
		TEXT("non_critical_hits_inflict_no_ailments"),
		// "Chance rolls on your hits are made twice and the worse result kept"
		// (D2-5), a flag read by CataclysmChanceRolls::WorseOfTwo. The same slice.
		TEXT("hit_chance_rolls_twice_worse_kept"),
		// THE NECROMANCER TREE EDIT (the owner's, 2026-12-21). The Fervour a minion's kill beyond 10 metres pays, its starting
		// node's "or to one of your minions", read by UCataclysmFervour::GainOnEnemyDeathNearby. No attribute and no base.
		TEXT("fervour_on_far_enemy_death_to_a_minion"),
		// And Grave Pact's: what a permanent minion is restored to when another dies in its place, read by
		// UCataclysmNecromancerArmy::AnotherDiesFor.
		TEXT("another_minion_dies_for_a_permanent_one_restoring_percent"),
		// And Grave Robber's: whether a minion raised on remains takes the dead creature's rarity, read by
		// UCataclysmRemains::RarityTakenFrom.
		TEXT("minion_on_remains_takes_rarity"),
		// And Bone Armour's: the per cent of the character's maximum health a hit must be above for a minion to take it,
		// read by UCataclysmNecromancerArmy::LeftAfterAMinionTakes.
		TEXT("minion_takes_hits_above_health_percent"),
		// And Bound Bones': whether a hit on one minion is divided among all, read by
		// UCataclysmNecromancerArmy::OwnPartOfADividedHit.
		TEXT("minion_hits_divided_among_minions"),
		// And Strength in Numbers': the share of its own blow a minion deals to an enemy the character hit, read by
		// UCataclysmNecromancerArmy::NoteYourHit and StrikeWithYou.
		TEXT("minions_strike_what_you_hit_percent"),
		// And Gathering Dark's: how far from the character a minion may stand for a Heavy skill to start from it, read by
		// UCataclysmNecromancerArmy::MinionASkillStartsFrom.
		TEXT("skill_starts_from_a_minion_within_metres"),
		// THE OWNER'S MASOCHIST TREE EDIT OF 2026-12-21. Deficit's "Health you owe counts as missing for everything that
		// asks how low your health is", a flag read by UCataclysmHealthDebt::HealthCounted.
		TEXT("health_owed_counts_as_missing"),
		// Doctrine Made Flesh's "for 2 seconds", read by UCataclysmContagion::CopyEveryDebuff. Above nought means held.
		TEXT("debuffs_copied_seconds"),
		// Communion of Pain, Doctrine of Pain and Wounds That Feed, all three read by UCataclysmNova::EachSecond.
		TEXT("overflow_nova_damage_per_fervour"),
		TEXT("aura_damage_per_shared_debuff"),
		TEXT("leech_restored_harms_enemies_near"),
		// Exsanguinate and Blood Tithe, both read by UCataclysmAbilitySystemComponent::NoteHealthCostPaid.
		TEXT("health_cost_strike_damage_per_percent"),
		TEXT("health_cost_takes_off_cooldowns_seconds"),
		// Flesh Craver, read by UCataclysmLeech::ReturnDamageTaken, and Stigmatic, by UCataclysmDebuffs::SpendOneOnABigHit.
		TEXT("melee_hits_return_damage_taken_percent"),
		TEXT("debuff_spent_on_a_big_hit"),
		// Glutton, the barrier's limit, read by UCataclysmAbilitySystemComponent::BarrierCapPercent; and Low Life, read
		// while the conditions are filled (UCataclysmAbilitySystemComponent::CurrentConditions).
		TEXT("healing_overflow_barrier_cap_percent"),
		TEXT("fervour_held_counts_twice_up_to"),
		// Flagellant, read by UCataclysmSkillEffects::DealAtOnceWhatWouldKill. Above nought means held.
		TEXT("damage_over_time_dealt_at_once_when_it_would_kill"),
		// Sanguine Ledger, read by UCataclysmGameplayAbility::FervourShortfallPaidFromHealth. Above nought means held.
		TEXT("ultimate_fervour_shortfall_paid_from_health"),
		// Reciprocity, read by UCataclysmRetaliation::StrikesAsYourOwnHitsFor. Above nought means held.
		TEXT("retaliation_strikes_as_your_own_hits"),
	};
	return Stats;
}

const TMap<FString, FGameplayAttribute>&
UCataclysmPlayerClassStats::StatToAttribute()
{
	// BUILT ONCE ON FIRST USE RATHER THAN AS A FILE-SCOPE STATIC. An
	// FGameplayAttribute wraps an FProperty found by reflection, and the
	// reflection data for these attribute sets is not ready during static
	// initialisation.
	static const TMap<FString, FGameplayAttribute> Map = []
	{
		using Vital = UCataclysmVitalAttributeSet;
		using Combat = UCataclysmCombatAttributeSet;
		using Resource = UCataclysmClassResourceAttributeSet;
		using Resistance = UCataclysmResistanceAttributeSet;
		using Primary = UCataclysmPrimaryAttributeSet;

		return TMap<FString, FGameplayAttribute>{
			// THE EIGHT PRIMARY ATTRIBUTES, ADDED FOR ISSUES #50 AND #897.
			// The attribute set existed and every player carried it, the table
			// saying what a point is worth existed, and the arithmetic existed
			// -- and nothing wrote any of the eight, so the eight affixes that
			// increase them printed a number on a tool tip and changed nothing.
			//
			// THEY ARE RESOLVED BEFORE EVERY OTHER STAT, and ApplyTo does that
			// deliberately rather than relying on this map's order, which is a
			// hash order and says nothing. An attribute has to be finished
			// before the sixteen stats it scales can be started.
			{TEXT("agility"), Primary::GetAgilityAttribute()},
			{TEXT("ferocity"), Primary::GetFerocityAttribute()},
			{TEXT("constitution"), Primary::GetConstitutionAttribute()},
			{TEXT("vitality"), Primary::GetVitalityAttribute()},
			{TEXT("mind"), Primary::GetMindAttribute()},
			{TEXT("spirit"), Primary::GetSpiritAttribute()},
			{TEXT("efficacy"), Primary::GetEfficacyAttribute()},
			{TEXT("luck"), Primary::GetLuckAttribute()},

			// The pools and what refills them.
			{TEXT("max_health"), Vital::GetMaxHealthAttribute()},
			{TEXT("max_mana"), Vital::GetMaxManaAttribute()},
			{TEXT("max_energy_shield"), Vital::GetMaxEnergyShieldAttribute()},
			// THE THREE RATES, UNDER THE NAMES THEIR READER USES. Issue #1038.
			// `UCataclysmRegeneration::ApplyStep` asks for each of these by name
			// rather than reading the attribute, so that a bonus carrying a
			// condition or a scale reaches it; a name written twice and spelled
			// differently would fall back to the attribute in silence, which is
			// the argument `UCataclysmItemModifiers::AttackDamageStat` makes.
			{FString(UCataclysmRegeneration::HealthRegenStat),
			 Vital::GetHealthRegenAttribute()},
			{FString(UCataclysmRegeneration::ManaRegenStat),
			 Vital::GetManaRegenAttribute()},
			{FString(UCataclysmRegeneration::EnergyShieldRegenStat),
			 Vital::GetEnergyShieldRegenAttribute()},
			{TEXT("life_leech"), Vital::GetLifeLeechAttribute()},

			// HOW FAR HEALING MAY TAKE THIS CHARACTER, as a reduction of the
			// ceiling. Issue #988. Zero for every class, and the Masochist's
			// Point of No Return keystone is its only source. Here for the
			// same reason every other node-supplied stat is: a passive node
			// granting a stat this map does not name grants nothing and
			// reports nothing.
			{TEXT("healing_ceiling_reduction"),
			 Vital::GetHealingCeilingReductionAttribute()},

			// AND HOW MUCH OF EACH AMOUNT ARRIVES, as a reduction. Issue #41,
			// slice 5. Zero for every class; its sources are dungeon modifiers
			// and enchantments rather than a class line. Here for the reason
			// the ceiling above is here: a stat this map does not name is
			// granted in silence and reaches no attribute.
			{TEXT("healing_received_reduction"),
			 Vital::GetHealingReceivedReductionAttribute()},

			// THE OTHER TWO LEECHES JOINED IT IN ISSUE #895. Life leech had an
			// entry here and the other two did not, so two of the three affixes
			// were dropped before they reached an attribute. All three then
			// reached one nothing read, which is what that issue was about.
			//
			// NO CLASS LINE NAMES EITHER. game/Data/ClassStats.csv gives the
			// Ravager 3% life leech and no class any mana or energy shield
			// leech, so gear is the only source of those two.
			{TEXT("mana_leech"), Vital::GetManaLeechAttribute()},
			{TEXT("energy_shield_leech"),
			 Vital::GetEnergyShieldLeechAttribute()},

			// The class's own resource. Its maximum only -- see the header.
			{TEXT("class_resource"), Resource::GetMaxClassResourceAttribute()},

			// THE THREE RATES THAT MOVE FERVOUR. Issue #954, and they are here
			// for the reason every other entry is: a passive node granting a
			// stat with no attribute behind it grants nothing and reports
			// nothing. `ApplyTo` loops over THIS map, so a stat missing from it
			// is dropped before it reaches a character.
			//
			// A BASE OF ZERO FOR EVERY CLASS, from `game/Data/ClassStats.csv`,
			// and that is the design rather than a gap. A character gains no
			// Fervour and loses none until it spends a point on a tree's
			// generator node -- the Masochist's grants 1 to each of the three --
			// which is what makes that node worth a point.
			{TEXT("fervour_from_damage"),
			 Resource::GetFervourFromDamageAttribute()},
			{TEXT("fervour_from_cost"),
			 Resource::GetFervourFromCostAttribute()},
			{TEXT("fervour_lost_to_healing"),
			 Resource::GetFervourLostToHealingAttribute()},

			// WHAT EVERY SKILL COSTS IN HEALTH BEYOND ITS OWN COST. Issue #970,
			// and here for the same reason as the three rates above: a passive
			// node granting a stat this map does not name grants nothing and
			// reports nothing. The Masochist's Deeper Cuts node is its only
			// source, and it is zero for every class until a point is spent
			// there.
			{TEXT("added_health_cost"),
			 Resource::GetAddedHealthCostAttribute()},

			// AND THE SAME THING MEASURED AGAINST CURRENT HEALTH INSTEAD.
			// Issue #986. Two stats and not one, because a share of current
			// health cannot kill and a share of maximum health can; the
			// project owner drew that line and `docs/DECISIONS.md` records
			// it. The Masochist's Exsanguinate keystone is its only source.
			{TEXT("added_health_cost_of_current"),
			 Resource::GetAddedHealthCostOfCurrentAttribute()},

			// AND WHAT SHARE OF A COST IS TAKEN LATER RATHER THAN NOW.
			// Issue #991. Zero for every class, and the Masochist's Deferred
			// Payment node is its only source. Here for the same reason every
			// other node-supplied stat is: a passive node granting a stat this
			// map does not name grants nothing and reports nothing.
			{TEXT("deferred_health_cost_share"),
			 Resource::GetDeferredHealthCostShareAttribute()},

			// AND HOW FAR ONE FURTHER PAYMENT PUSHES A DEBT OUT, in seconds.
			// Issue #995. Zero for every class, and the Masochist's Rolling
			// Debt node is its only source.
			{TEXT("health_debt_delay_extension"),
			 Resource::GetHealthDebtDelayExtensionAttribute()},

			// AND WHETHER A DEBT IS NEVER TAKEN ON A TIMER AT ALL. Issue #997.
			// Zero for every class, and the Masochist's The Reckoning keystone
			// is its only source.
			{TEXT("health_debt_cleared_only_by_a_kill"),
			 Resource::GetHealthDebtClearedOnlyByAKillAttribute()},

			// AND WHETHER HEALING STOPS REMOVING FERVOUR AT ALL. Issue #1006.
			// Zero for every class. The Masochist's The Edge sets it, while its
			// holder is low on health.
			{TEXT("fervour_loss_suppressed"),
			 Resource::GetFervourLossSuppressedAttribute()},

			// AND HOW MUCH FERVOUR ARRIVES EVERY SECOND FROM NOTHING HAPPENING.
			// Issue #1008. Zero for every class; the Masochist's Bloodletting
			// is one source.
			{TEXT("fervour_per_second"),
			 Resource::GetFervourPerSecondAttribute()},

			// AND BOTH HALVES OF THE RITUALIST'S GENERATOR. Issue #1518. Zero
			// for every class, and the Ritualist tree's starting node is the
			// only source of either: "1 per second for each minion you have,
			// not counting traps and gadgets, and 5 when a minion, trap or
			// gadget of yours dies".
			//
			// THE RATE IS A SEPARATE STAT FROM `fervour_per_second` ABOVE, so
			// that tree's `Binding Sigils` node -- "+2% increased Fervour
			// gained from your minions" -- cannot also increase the Masochist's
			// Bloodletting, which grants Fervour for being hurt. One
			// character can reach all 24 class trees, so holding both is
			// ordinary.
			//
			// THE RATE'S ATTRIBUTE STAYS AT ZERO even for a Ritualist holding
			// the node, because its row carries the scale
			// `minions_held_besides_devices` and a scaled bonus is worked out
			// when it is asked for rather than folded in. The entry is still
			// needed for the reason the two
			// below give: `ApplyTo` loops over THIS map, and a stat missing
			// from it is dropped before `StatForSkill` could be asked.
			{FString(UCataclysmFervour::FromMinionsStat),
			 Resource::GetFervourFromMinionsAttribute()},

			// AND ALL THREE OF THE RAVAGER'S. Issue #1515. Zero for every
			// class, and `Ravager_basic_spine_000` is the only source of any
			// of them: "Enemies in reach generate Fervour ... Fervour decays
			// at 5 per second after 3 seconds with no enemy within 4 metres."
			//
			// THE RATE IS A SEPARATE STAT FROM BOTH ABOVE, for the reason the
			// minion rate gives for being separate from the flat one. `Held
			// Ground` reads "+2% increased Fervour gained from enemies near
			// you", and a shared stat would hand that increase to Bloodletting and
			// to the Ritualist's minions as well.
			//
			// THE RATE'S ATTRIBUTE STAYS AT ZERO even for a Ravager holding the
			// node, because its row carries the scale `enemies_in_reach` and a
			// scaled bonus is worked out when it is asked for rather than
			// folded in. The entry is needed anyway: `ApplyTo` loops over THIS
			// map, and a stat missing from it is dropped before `StatForSkill`
			// could be asked.
			//
			// THE RADIUS IS A STAT AND THE DELAY IS NOT. Two nodes grant the
			// radius and their flat values sum to the 8 that `No Ground Given`
			// names; no node anywhere changes the three seconds, so that is a
			// constant in `UCataclysmFervour`.
			{FString(UCataclysmFervour::PerEnemyInReachStat),
			 Resource::GetFervourPerEnemyInReachAttribute()},
			{FString(UCataclysmFervour::DecayPerSecondStat),
			 Resource::GetFervourDecayPerSecondAttribute()},
			{FString(UCataclysmFervour::DecayGraceMetresStat),
			 Resource::GetFervourDecayGraceMetresAttribute()},

			// AND THE RAVAGER'S FIRST FERVOUR SPENDER. Issue #1515. Zero for
			// every class, and `Ravager_basic_d_c1` Wrung Out is its only
			// source. Without this entry the row would be dropped by `ApplyTo`
			// before `StatForSkill` could be asked, and a kill would restore
			// nothing while the node looked built.
			{FString(UCataclysmFervour::HealthRestoredOnKillStat),
			 Resource::GetHealthRestoredOnKillAttribute()},

			// AND THE RAVAGER'S SECOND. Issue #1515. Zero for every class, and
			// `Ravager_basic_b_b2` Bought With Ruin is its only source. Without
			// this entry the row would be dropped by `ApplyTo` before
			// `StatForSkill` could be asked, and an attack would buy nothing
			// while the node looked built.
			{FString(UCataclysmFervour::IncreasedDamageBoughtPerExtraEnemyHitStat),
			 Resource::GetIncreasedDamageBoughtPerExtraEnemyHitAttribute()},

			// AND THE LAST CLAUSE OF THE RAVAGER'S GENERATOR. Issue #1515. Zero for
			// every class, and `Ravager_basic_spine_000` is its only source.
			// Without this entry the row would be dropped by `ApplyTo` before
			// `StatForSkill` could be asked, and an attack would earn nothing while
			// the node looked built.
			{FString(UCataclysmFervour::PerEnemyHitStat),
			 Resource::GetFervourPerEnemyHitAttribute()},

			// AND THE DEATH RULE THAT COSTS NOTHING. Issue #1515. Zero for every
			// class; the Ritualist's Fed by the Fallen is its only source. Without
			// this entry the row would be dropped by `ApplyTo` before
			// `StatForSkill` could be asked, and a death nearby would pay nothing
			// while the option looked built.
			{FString(UCataclysmFervour::OnEnemyDeathNearbyStat),
			 Resource::GetFervourOnEnemyDeathNearbyAttribute()},
			{FString(UCataclysmFervour::OnMinionDeathStat),
			 Resource::GetFervourOnMinionDeathAttribute()},

			// AND BOTH HALVES OF THE LAST DROP. Issue #1051. Zero for every class,
			// and the first option of the Masochist's The Final Vow is the only
			// source of either. Both rows carry a health condition, so both
			// attributes stay at zero even for a character holding the option and
			// both are asked for through the stat pipeline rather than read. The
			// entries are still needed, because `ApplyTo` loops over THIS map and a
			// stat missing from it is dropped before `StatForSkill` could be asked.
			{FString(UCataclysmFervour::PerCastStat),
			 Resource::GetFervourPerCastAttribute()},
			{FString(UCataclysmSkillTemplate::HealthCostSuppressedStat),
			 Resource::GetHealthCostSuppressedAttribute()},

			// AND THE FLAG SAYING A CHARACTER HAS TRADED ITS MANA POOL FOR
			// HEALTH. Issue #1067. Zero for every class, and the first option
			// of the Masochist's first capstone is its only source.
			{FString(UCataclysmSkillTemplate::ManaPoolBecomesHealthStat),
			 Resource::GetManaPoolBecomesHealthAttribute()},

			// AND WHETHER DROPPING BELOW HALF HEALTH TURNS DAMAGE INTO BLEEDING,
			// with how long one turn of that lasts beside it. Issue #985. The
			// Masochist's The Breaking Point is the flag's only source; the
			// window has a base of 3 seconds on the Masochist's own class stat
			// line, because "lasts 3 seconds, increased by 5% per point" is a
			// base plus an increase and an increase needs something under it.
			{TEXT("damage_to_bleeding_on_low_health"),
			 Resource::GetDamageToBleedingOnLowHealthAttribute()},
			{TEXT("damage_to_bleeding_window"),
			 Resource::GetDamageToBleedingWindowAttribute()},

			// AND ALL THREE OF ROCK BOTTOM'S. Issue #1069. Zero for every
			// class, and the first option of the Masochist's third capstone is
			// the only source of any of them. Neither of the two flags is asked
			// for through the pipeline by a route that would work without an
			// entry here: `ApplyTo` loops over THIS map, and a stat missing
			// from it is dropped before `StatForSkill` could ever be asked.
			{FString(UCataclysmHealthDebt::UnpayableBecomesDebtStat),
			 Resource::GetUnpayableHealthCostBecomesDebtAttribute()},
			{FString(UCataclysmHealthDebt::ClearedOnDroppingLowStat),
			 Resource::GetDebtClearedOnDroppingLowAttribute()},
			{FString(UCataclysmFervour::OnDroppingLowStat),
			 Resource::GetFervourOnDroppingLowAttribute()},

			// AND BOTH OF CARNIVORE'S. Issue #1071. Zero for every class, and
			// the second option of the Masochist's fourth capstone is the only
			// source of either. One says a hit taken grants a stack of Carnage
			// and the other says Carnage has no maximum.
			{FString(UCataclysmStacks::CarnageFromDamageTakenStat),
			 Resource::GetCarnageFromDamageTakenAttribute()},
			{FString(UCataclysmStacks::CarnageHasNoMaximumStat),
			 Resource::GetCarnageHasNoMaximumAttribute()},

			// What keeps a hit from landing in full.
			{TEXT("armor"), Combat::GetArmorAttribute()},

			// EVASION AND BLOCK, WHICH NO CLASS LINE NAMES AND GEAR SUPPLIES
			// ENTIRELY. UCataclysmDamageCalculation rolls both -- evasion at
			// line 278 and a block at line 323 -- and until issue #894 neither
			// attribute could ever hold anything but the zero it starts at,
			// because the four affixes granting them were dropped here.
			//
			// A ZERO BASE IS THE DESIGN AND NOT A GAP. The design document says
			// a class "does not need a base above zero for every stat" and that
			// a class with no base evasion is "how a class declines to care
			// about a stat". An INCREASED evasion affix on a character with no
			// flat evasion therefore still grants nothing, which is the
			// pipeline working rather than this entry failing.
			{TEXT("evasion"), Combat::GetEvasionAttribute()},
			{TEXT("block_chance"), Combat::GetBlockChanceAttribute()},
			{TEXT("damage_reduction"), Combat::GetDamageReductionAttribute()},
			{TEXT("crowd_control_resistance"),
			 Combat::GetCrowdControlResistanceAttribute()},
			{FString(UCataclysmRetaliation::AmountStat),
			 Combat::GetRetaliationAttribute()},

			// AND HOW FAR THAT REACHES, AND WHETHER IT LEECHES. Issues #1047 and
			// #1048. Zero for every class, and one capstone option is the only
			// source of each: The First Vow's Reprisal Wave and The Second Vow's
			// Feeding Wound. Here for the reason every other node-supplied stat
			// is: `ApplyTo` loops over this map, so a stat missing from it is
			// dropped before it reaches a character.
			//
			// A RADIUS IN METRES AND A FLAG. Both rows carry no condition and no
			// scale, so both ARE folded into their attributes, and
			// `UCataclysmRetaliation` asking for the stat and reading the
			// attribute give the same answer today. It asks anyway, so that a
			// future row carrying a condition works.
			{FString(UCataclysmRetaliation::RadiusMetresStat),
			 Combat::GetRetaliationRadiusMetresAttribute()},
			{FString(UCataclysmRetaliation::LeechesStat),
			 Combat::GetRetaliationLeechesAttribute()},

			// AND THE TWO STATS BEHIND A DEBUFF SPREADING FROM THE CHARACTER TO
			// AN ENEMY. Issues #1057 and #1058. Zero for every class; Beacon of
			// Despair and Contagious Torment are the only sources of either.
			//
			// HERE FOR THE REASON EVERY OTHER NODE-SUPPLIED STAT IS: `ApplyTo`
			// loops over THIS map, so a stat missing from it is never resolved,
			// is never recorded in the character's stat inputs, and answers its
			// fallback for ever. Both are read through `StatForSkill`, which
			// falls back to the attribute, so a missing entry here would leave
			// both nodes granting nothing and reporting nothing.
			{FString(UCataclysmContagion::AuraDurationStat),
			 Combat::GetAuraDebuffDurationAttribute()},
			{FString(UCataclysmContagion::TormentChanceStat),
			 Combat::GetDebuffSpreadChanceAttribute()},

			// AND THE TWO THAT FINISH THE MASOCHIST TREE. Issues #1060 and
			// #1061. The chance a dying creature's debuffs pass to whatever
			// stands by its body, and the increased damage a character deals
			// to an enemy carrying a debuff it also carries. Zero for every
			// class, and one node of one tree supplies each.
			{FString(UCataclysmContagion::DeathChanceStat),
			 Combat::GetDeathSpreadChanceAttribute()},
			{FString(UCataclysmDebuffs::SharedDebuffDamageStat),
			 Combat::GetDamageVsSharedDebuffAttribute()},

			// AND HOW LONG A LASTING HARMFUL EFFECT ON THE CHARACTER RUNS. Issue
			// #1033. A hundred for every class, from `EngineSuppliedBases` below,
			// and two Masochist nodes raise it. Here for the reason every other
			// node-supplied stat is: `ApplyTo` loops over this map, so a stat
			// missing from it is dropped before it reaches a character.
			{FString(UCataclysmDebuffs::DurationStat),
			 Combat::GetDebuffDurationTakenAttribute()},

			// AND WHETHER THEY STOP COUNTING DOWN AT ALL. Issue #1070. Zero for
			// every class, and the third option of the Masochist's third
			// capstone is its only source. The attribute stays zero even for a
			// character holding that option, because its row carries a health
			// condition; the entry is still needed, because `ApplyTo` loops
			// over this map and a stat missing from it never reaches the
			// character's recorded stat line for `StatForSkill` to find.
			{FString(UCataclysmDebuffs::DoNotExpireStat),
			 Combat::GetDebuffsDoNotExpireAttribute()},

			// AND WHETHER THIS CHARACTER'S SKILLS MAY BE USED AT ALL. Issue
			// #41, slice 3. Zero for every class; its sources are an
			// enchantment scoped to the Movement slot, one scoped to the
			// Ultimate slot, and the dungeon modifier
			// Edict of Silence unscoped.
			//
			// THE CONSTANT AND NOT THE SPELLED-OUT NAME, as the entry above
			// does. One spelling of a stat name is the point: a second one is
			// how the refusal that reads it and the map that records it drift
			// apart, and nothing would report the disagreement.
			//
			// WITHOUT THIS ENTRY THE LOCK CANNOT WORK AT ALL, which is worth
			// saying because it looks like bookkeeping. `ApplyTo` resolves only
			// the stats this map names, so a stat missing from it never has its
			// inputs recorded and `StatForSkill` answers its fallback for ever.
			{FString(UCataclysmSkillSlots::LockedStat),
			 Combat::GetSkillLockedAttribute()},

			// THE EIGHT RESISTANCES, AND GEAR IS THE ONLY SOURCE OF ANY OF
			// THEM. The three resistance families in game/Data/Affixes.csv are
			// the only thing in the game that grants resistance and no class
			// line names one, so before issue #894 every hit a player took was
			// resolved against a resistance of zero however much resistance
			// gear they were wearing.
			//
			// THE KEYS MATCH UCataclysmItemModifiers::ResistanceStatFor, which
			// builds "resistance_<type>" in lower case out of the damage type
			// name. A key that stopped matching would go back to dropping the
			// affix in silence, which is what
			// Cataclysm.Equipment.EveryStatAnAffixGrantsHasAnAttributeBehindIt
			// fails on.
			//
			// A PLAYER CARRIES THE PER-TYPE SET AND AN ENEMY CARRIES ONE
			// FIGURE. UCataclysmDamageCalculation reads both and adds them, so
			// writing these eight changes nothing about an enemy, which holds
			// UCataclysmAllResistanceAttributeSet instead and is skipped by the
			// HasAttributeSetForAttribute check below.
			{TEXT("resistance_war"), Resistance::GetWarResistanceAttribute()},
			{TEXT("resistance_demonic"),
			 Resistance::GetDemonicResistanceAttribute()},
			{TEXT("resistance_death"), Resistance::GetDeathResistanceAttribute()},
			{TEXT("resistance_pestilence"),
			 Resistance::GetPestilenceResistanceAttribute()},
			{TEXT("resistance_famine"),
			 Resistance::GetFamineResistanceAttribute()},
			{TEXT("resistance_celestial"),
			 Resistance::GetCelestialResistanceAttribute()},
			{TEXT("resistance_chaos"), Resistance::GetChaosResistanceAttribute()},
			{TEXT("resistance_void"), Resistance::GetVoidResistanceAttribute()},

			// What a hit is worth.
			//
			// THE TWO WEAPON STATS ARE HERE AND NO CLASS LINE NAMES THEM, which
			// is why they were absent until issue #845. game/Data/ClassStats.csv
			// has no attack damage or attack speed column, so BaseFor answers
			// zero for both, and that is the right base rather than a gap:
			//
			//   attack_damage  is entirely supplied by what is worn. A weapon's
			//     damage is an `attack_damage` implicit on its base, so
			//     GatherModifiers already hands it over as a flat modifier. Two
			//     worn weapons therefore SUM without anything here summing them,
			//     a two-handed weapon doubles because ImplicitValue doubles it,
			//     and a Shield contributes nothing because it carries no such
			//     implicit. The design's blend rule falls out of the pipeline.
			//
			//   attack_speed  cannot work that way. A weapon's swing rate is its
			//     own column rather than an implicit, and rates AVERAGE rather
			//     than summing, so a base has to be supplied. That is what the
			//     BaseOverrides argument is for and it is the only stat using it.
			//
			// BEFORE THIS THEY REACHED NOTHING. Flat damage, increased damage and
			// increased attack speed all roll on Gloves, Necklace, Relic, Ring and
			// Weapon, so a player could wear five of each and none of them did
			// anything at all. UCataclysmEquipmentComponent::GatherModifiers
			// gathered them and this loop, being over the attribute map rather
			// than over the modifiers, silently dropped them.
			{TEXT("attack_damage"), Combat::GetAttackDamageAttribute()},
			{TEXT("attack_speed"), Combat::GetAttackSpeedAttribute()},

			// CRITICAL STRIKE CHANCE IS THE SKILL'S BASE SCALED BY GEAR, which
			// is what the design says in as many words: "Critical strike chance
			// belongs to the skill, not the character. Each skill carries its
			// own base chance, and the character's gear and attributes scale
			// it." So the base arrives through BaseOverrides exactly as attack
			// speed does, from UCataclysmEquipmentComponent::
			// StatBasesFromWeapons, and the four affixes that name it are
			// ordinary modifiers on top.
			//
			// UNTIL ISSUE #894 UCataclysmWeaponSlotsComponent WROTE IT INSTEAD,
			// with SetNumericAttributeBase, so a gear affix could not have
			// scaled it even had it arrived: the write replaced the whole value
			// every time a weapon was equipped. That write is gone and this is
			// the only writer, which is the same resolution issue #845 reached
			// for attack damage when two places were writing one attribute.
			{TEXT("crit_chance"), Combat::GetCritChanceAttribute()},
			{TEXT("crit_multiplier"), Combat::GetCritMultiplierAttribute()},

			// Penetration cuts into a defender's resistance, and is read at
			// CataclysmVitalAttributeSet.cpp where the hit is resolved.
			{TEXT("penetration"), Combat::GetPenetrationAttribute()},

			// AND ARMOUR PENETRATION CUTS INTO ITS ARMOUR, which is a second
			// stat and not the same one. Added on 2026-09-05 while building the
			// character sheet, which is what noticed it was missing: the sheet
			// looks every one of its 46 stats up in this map, and this was the
			// only one with no entry.
			//
			// THE ATTRIBUTE WAS READ AND NEVER WRITTEN. Issue #520 added
			// `UCataclysmCombatAttributeSet::ArmorPenetration` so that
			// `FCataclysmIncomingHit::ArmorPenetration` would have a source, and
			// `CataclysmVitalAttributeSet.cpp` does read it into the hit -- but
			// `ApplyTo` loops over THIS map, so a stat missing from it is
			// dropped before it can reach the attribute. Nothing in
			// `game/Data/` names the stat yet, so no behaviour changes today and
			// what changes is that it now can. Issue #1252 carries the rest:
			// enchantments grant stats since issue #45, and the three meant to
			// grant this one state ranges. Since 2026-09-11 an item keeps where
			// inside a range it rolled, but no effect row is written for those
			// three yet.
			{TEXT("armor_penetration"), Combat::GetArmorPenetrationAttribute()},

			{TEXT("spell_damage"), Combat::GetSpellDamageAttribute()},

			// THE EIGHT CONDITIONAL DAMAGE STATS, one per damage type. Issue
			// #895. Each applies only when the target IS that type: "They read
			// the target, not the weapon. An enemy has a damage type of its
			// own, which is its Cataclysm's." No class line names any of the
			// eight, so gear is their only source.
			{TEXT("damage_vs_war"), Combat::GetDamageVsWarAttribute()},
			{TEXT("damage_vs_demonic"), Combat::GetDamageVsDemonicAttribute()},
			{TEXT("damage_vs_death"), Combat::GetDamageVsDeathAttribute()},
			{TEXT("damage_vs_pestilence"),
			 Combat::GetDamageVsPestilenceAttribute()},
			{TEXT("damage_vs_famine"), Combat::GetDamageVsFamineAttribute()},
			{TEXT("damage_vs_celestial"),
			 Combat::GetDamageVsCelestialAttribute()},
			{TEXT("damage_vs_chaos"), Combat::GetDamageVsChaosAttribute()},
			{TEXT("damage_vs_void"), Combat::GetDamageVsVoidAttribute()},
			{TEXT("area_of_effect"), Combat::GetAreaOfEffectAttribute()},
			{TEXT("dot_damage"), Combat::GetDotDamageAttribute()},
			{TEXT("dot_frequency"), Combat::GetDotFrequencyAttribute()},
			{TEXT("dot_duration"), Combat::GetDotDurationAttribute()},

			// THE TWO SIDES OF A STAGGER THIS CHARACTER APPLIES. Issue #45.
			// `stagger_duration` is a percentage of normal like the three above
			// it; `stagger_health_ceiling_reduction` is percentage points taken
			// off the health above which a target cannot be staggered, and is a
			// REDUCTION so that zero changes nothing.
			//
			// NEITHER IS `debuff_duration_taken`, which is the TARGET's and
			// lengthens every timed effect put on it. Both reach one stagger.
			//
			// THE CONSTANTS AND NOT THE SPELLED-OUT NAMES, for the reason the
			// skill lock entry above gives: `ApplyStagger` reads these stats by
			// the same constants, and a second spelling is how the code that
			// reads a stat and the map that records it drift apart with nothing
			// reporting the disagreement.
			//
			// `stagger_duration` ALSO NEEDS AN ENTRY IN `EngineSuppliedBases`
			// below, and that is not bookkeeping. Its base of 100 lives in the
			// attribute set's constructor, which `ApplyTo` overwrites: `BaseFor`
			// answers zero for a stat no class line names, and the recorded stat
			// line would then hold zero. Every stagger a player applied would be
			// scaled to nothing and refused.
			{FString(UCataclysmSkillEffects::StaggerDurationStat),
			 Combat::GetStaggerDurationAttribute()},
			{FString(UCataclysmSkillEffects::StaggerHealthCeilingStat),
			 Combat::GetStaggerHealthCeilingReductionAttribute()},

			// AND HOW LONG A SKILL THIS CHARACTER LANDS KNOCKS ITS TARGET DOWN
			// FOR. Issue #45, for "Charge skills knock down enemies they hit for
			// 1-2 seconds". Zero for every class; one enchantment is its only
			// source, and it scopes itself to charge skills with its own
			// `RequiredTags` rather than through this name.
			//
			// NO ENGINE-SUPPLIED BASE, UNLIKE `stagger_duration` ABOVE IT. That
			// one is written `increased` over a base of 100, so a base of zero
			// would make it worth nothing. This is written `flat`, and a flat row
			// supplies its own stat, so zero is the right answer for a character
			// without the row.
			{FString(UCataclysmSkillEffects::KnockdownSecondsStat),
			 Combat::GetKnockdownSecondsAttribute()},

			// Everything else the class table names.
			{TEXT("movement_speed"), Combat::GetMovementSpeedAttribute()},

			// COOLDOWN REDUCTION JOINED THEM IN ISSUE #895. No class line names
			// it, so gear and the Efficacy attribute are its only sources, and
			// without an entry here the affix granting it was dropped before it
			// reached the attribute UCataclysmGameplayAbility::ApplyCooldown
			// now reads.
			{TEXT("cooldown_reduction"),
			 Combat::GetCooldownReductionAttribute()},

			// THE CHANCE A SKILL DOES NOT GO ON COOLDOWN AT ALL. Issue #973.
			// The Masochist's The Catalyst node is its only source and it is
			// zero for every class. The attribute it writes here stays at zero
			// too, because that node's bonus carries a health condition and a
			// conditional bonus is never folded into an attribute -- but the
			// entry is still needed, because `ApplyTo` loops over this map and
			// a stat missing from it is dropped before `StatForSkill` could
			// ever be asked for it.
			{TEXT("cooldown_skip_chance"),
			 Combat::GetCooldownSkipChanceAttribute()},

			{TEXT("loot_quantity"), Combat::GetLootQuantityAttribute()},

			// MAGIC FIND JOINED LOOT QUANTITY IN ISSUE #896. No class line
			// names it -- the design gives it a baseline of zero, since it is
			// "an added percentage rather than a percentage of something" --
			// so gear is its only source, and without an entry here the two
			// affixes granting it were dropped before they reached anything.
			{TEXT("magic_find"), Combat::GetMagicFindAttribute()},

			// HOW MUCH DAMAGE THE CHARACTER TAKES, at 100 for normal, and the
			// same again for a hit that is damage over time. Issue #1026. No
			// class line names either and none should: no affix grants them, no
			// class differs on them, and passive nodes are their only source,
			// which is the rule that keeps a stat off the character sheet (written
			// out in `Cataclysm.Attributes.CharacterSheetIsComplete` until issue
			// #2928 removed its counts). Their base of
			// 100 comes from `EngineSuppliedBases` below.
			//
			// BOTH ATTRIBUTES STAY AT 100 FOR EVERY CHARACTER TODAY, because all
			// three nodes that move them carry a condition and a conditional
			// bonus is never folded into an attribute.
			// `UCataclysmDamageCalculation::Resolve` asks for the stat rather
			// than reading the attribute. The entries are still needed, because
			// `ApplyTo` loops over THIS map and a stat missing from it is dropped
			// before `StatForSkill` could ever be asked for it.
			{TEXT("damage_taken"), Combat::GetDamageTakenAttribute()},
			{TEXT("damage_over_time_taken"),
			 Combat::GetDamageOverTimeTakenAttribute()},

			// AND WHETHER DAMAGE OVER TIME DEALS THIS CHARACTER NOTHING AT ALL.
			// Issue #1039. Zero for every class, and the Masochist's Vessel
			// Unbroken capstone option is its only source. Here for the reason
			// every other node-supplied stat is: `ApplyTo` loops over this map,
			// so a stat missing from it is dropped before it reaches a
			// character.
			{FString(UCataclysmDamageCalculation::DebuffDamageSuppressedStat),
			 Combat::GetDebuffDamageSuppressedAttribute()},

			// THE CHANCE A MELEE CRITICAL STRIKE APPLIES BLEEDING. Issue #1032.
			// Zero for every class, and the Masochist's Mutilation Mastery is
			// its only source. Here for the reason every other node-supplied
			// stat is: `ApplyTo` loops over this map, so a stat missing from it
			// is dropped before it reaches a character.
			{TEXT("bleed_on_crit_chance"),
			 Combat::GetBleedOnCritChanceAttribute()},

			// THE CHANCE TO APPLY EACH AILMENT ON A HIT, eleven of them. Issue
			// #899. Zero for every class. The eleven Ailment affixes of
			// `game/Data/Affixes.csv` grant them as flat modifiers, and a passive
			// node or an enchantment row naming one adds to the same stat. Here
			// for the reason every other stat supplied by gear or by a node is:
			// `ApplyTo` loops over this map, so a stat missing from it is dropped
			// before it reaches a character. `UCataclysmAilments::Kinds` pairs
			// the same names with the same attributes, and
			// `Cataclysm.Ailments.EveryAilmentIsJoinedUpAcrossTheGame` checks that
			// the two agree.
			{TEXT("bleed_chance"), Combat::GetBleedChanceAttribute()},
			{TEXT("poison_chance"), Combat::GetPoisonChanceAttribute()},
			{TEXT("disease_chance"), Combat::GetDiseaseChanceAttribute()},
			{TEXT("void_splinter_chance"), Combat::GetVoidSplinterChanceAttribute()},
			{TEXT("necrosis_chance"), Combat::GetNecrosisChanceAttribute()},
			{TEXT("burn_chance"), Combat::GetBurnChanceAttribute()},
			{TEXT("madness_chance"), Combat::GetMadnessChanceAttribute()},
			{TEXT("cripple_chance"), Combat::GetCrippleChanceAttribute()},
			{TEXT("weaken_chance"), Combat::GetWeakenChanceAttribute()},
			{TEXT("shred_chance"), Combat::GetShredChanceAttribute()},
			{TEXT("stun_chance"), Combat::GetStunChanceAttribute()},

			// HOW LARGE A CRIPPLE OR A WEAKEN THIS CHARACTER APPLIES, in per
			// cent of the effect's own figure, where 100 is unchanged. Issue
			// #1767. They are here rather than in `StatsWithNoAttribute`
			// because they HAVE an attribute and need its base of 100: an
			// exempt stat is one bespoke code reads by name, and these are
			// read through this map like every other modifier.
			{TEXT("cripple_magnitude"), Combat::GetCrippleMagnitudeAttribute()},
			{TEXT("weaken_magnitude"), Combat::GetWeakenMagnitudeAttribute()},
			// AND WHAT ONE MINION RESERVES. Issue #1718. Applied to a figure the
			// skill's own row states. (How many minions may be active had a stat
			// here too, until issue #2787 removed the count caps.)
			{UCataclysmCommand::MinionReserveReductionStat,
			 Combat::GetMinionReserveReductionAttribute()},
			// AND THE THREE ENERGY-SHIELD KEYSTONES, WHICH ARE FLAGS. Issue
			// #1515. Each is zero or above zero and nothing in between means
			// anything, because each node states a RULE rather than a magnitude.
			// The halved rates two of them name are constants at their read sites,
			// since the design rows state them and nothing else grants them.
			{UCataclysmDamageCalculation::BleedDrainsEnergyShieldStat,
			 Combat::GetBleedDrainsEnergyShieldAttribute()},
			{UCataclysmDamageCalculation::ShieldAbsorbsWhatBypassesItStat,
			 Combat::GetShieldAbsorbsWhatBypassesItAttribute()},
			{UCataclysmRegeneration::ShieldRechargesWhileDamagedStat,
			 Combat::GetShieldRechargesWhileDamagedAttribute()},
			// AND ONE ENCHANTMENT'S FLAG BESIDE THEM, issue #1833: the shield
			// recharges at its full rate inside the wait.
			{UCataclysmRegeneration::ShieldRechargeHasNoDelayStat,
			 Combat::GetShieldRechargeHasNoDelayAttribute()},
			{UCataclysmRegeneration::ManaRegenRestoresShieldStat,
			 Combat::GetManaRegenRestoresShieldAttribute()},
			// AND THE TWO RAVAGER KEYSTONES THAT FORBID A DEFENCE. Issue #1515.
			// Both are flags. One is read on the DEFENDER, protecting its own
			// armour; the other on the ATTACKER, refusing the defender's evasion.
			{UCataclysmDamageCalculation::ArmorPenetrationSuppressedStat,
			 Combat::GetArmorPenetrationSuppressedAttribute()},
			{UCataclysmDamageCalculation::MeleeEvasionSuppressedStat,
			 Combat::GetMeleeEvasionSuppressedAttribute()},
			// AND THE ONE STAT THAT SERVES THREE MORE OF THEM. Issue #1515.
			// `Ravager_keystone_d_kA` Relentless grants it always;
			// `Ravager_keystone_spine_003` Unstoppable grants the same stat
			// while an enemy is within four metres, and `Ravager_keystone_a_kB`
			// Nothing Moves You at 50 or more Fervour. The three differ only in
			// their row's condition, so one entry here serves them all.
			{ACataclysmPlayerCharacter::MovementSpeedReductionSuppressedStat,
			 Combat::GetMovementSpeedReductionSuppressedAttribute()},
		};
	}();

	return Map;
}

const TMap<FName, float>& UCataclysmPlayerClassStats::EngineSuppliedBases()
{
	// A PLAIN FILE-SCOPE STATIC WOULD DO, unlike StatToAttribute above, because
	// these are floats rather than reflected properties. It is built inside a
	// lambda rather than from a plain braced list because the last group is
	// derived from another table rather than typed out; everything above that
	// group still reads as the same list of pairs it always was.
	static const TMap<FName, float> Map = []
	{
		TMap<FName, float> Built = {
			// HOW LONG ONE TURN OF THE BREAKING POINT'S CONVERSION LASTS, before any
			// points are spent. Issue #1025. The node reads "The conversion lasts 3
			// seconds, increased by 5% per point", so the 3 is a base and the 5 is
			// the per-point value on the passive effects sheet. Eight points make it
			// 4.2 seconds.
			//
			// UNTIL THIS EXISTED THE BASE WAS ZERO AND THE NODE DID NOTHING. The
			// increase multiplied nothing, the attribute was written as zero, and
			// `UCataclysmAbilitySystemComponent::NoteDamageConversionStarted` refuses
			// a window of zero, so no turn of the conversion ever began.
			{FName(UCataclysmDamageConversion::WindowStat),
			 UCataclysmDamageConversion::BaseWindowSeconds},

			// AND WHAT SHARE OF A HIT A CHARACTER TAKES, at 100 for normal, plus the
			// same again for a hit that is damage over time. Issue #1026.
			//
			// A HUNDRED BECAUSE IT IS THE IDENTITY FOR A MULTIPLIER. Three Masochist
			// nodes move these, and every one of them is written as a percentage of
			// what would otherwise arrive: "reduced by 1% per point", "take 20% more
			// damage", "take 25% less damage". A base of zero would make an increase
			// worth nothing and a `more` worth nothing, which is what
			// `test_every_stat_is_one_the_game_supplies` exists to refuse.
			//
			// HERE RATHER THAN ON THE `Default` CLASS LINE, though five stats of
			// exactly this shape sit there. The character sheet's rule (written out in
			// `Cataclysm.Attributes.CharacterSheetIsComplete` until issue #2928): a stat is off the character sheet when no affix grants
			// it, nothing scales it, it has no baseline of its own and one passive
			// node is its only source. The five on that line all fail that rule --
			// affixes grant them and the Ritualist starts at 110 area of effect --
			// and these two meet it. `docs/DECISIONS.md` records that promoting them
			// to a class line is right the day an affix grants one.
			{FName(UCataclysmDamageCalculation::DamageTakenStat),
			 UCataclysmDamageCalculation::NormalDamageTaken},
			{FName(UCataclysmDamageCalculation::DamageOverTimeTakenStat),
			 UCataclysmDamageCalculation::NormalDamageTaken},

			// AND WHAT SHARE A HIT KEEPS WHEN ITS CRITICAL ROLL FAILS, at 100.
			// Issue #1686. The same shape and the same reason: its one row is a
			// `more` of -20 to -35, so with no base every non-critical hit a
			// player lands would be multiplied by zero.
			{FName(UCataclysmDamageCalculation::NonCriticalDamageStat),
			 UCataclysmDamageCalculation::NormalNonCriticalDamage},

			// AND THE SHARE A BLOCK REMOVES, at the 50 a block has always
			// removed. Issue #1833 group E part 2, ruled 2026-10-02: "You block
			// for 65%-75% of damage instead of the normal 50%" adds its points to
			// this base. Capped where it is read, in `BlockShareOf`.
			{FName(UCataclysmDamageCalculation::BlockDamageReductionStat),
			 UCataclysmDamageCalculation::BlockDamageReduction},

			// AND WHAT SHARE A PROJECTILE'S LATER CONTACT KEEPS, at 100. Issue
			// #1686, for the same reason as the entry above: its one row is a
			// `more` of -20 to -35.
			{FName(UCataclysmDamageCalculation::ProjectileLaterHitDamageStat),
			 UCataclysmDamageCalculation::NormalProjectileLaterHitDamage},

			// AND WHAT SHARE A ZONE'S FIRST SWEEP DEALS, at 100. Issue #1686, for
			// the same reason: its one row is a `more` of -20 to -35.
			{FName(UCataclysmDamageCalculation::ZoneFirstSweepDamageStat),
			 UCataclysmDamageCalculation::NormalZoneFirstSweepDamage},

			// AND WHAT SHARE OF ITS STATED TIME A PERSISTENT AREA LASTS, at 100.
			// Ruled 2026-10-06: its one row is a `more` of -40 to -60.
			{FName(UCataclysmDamageCalculation::PersistentAreaDurationStat),
			 UCataclysmDamageCalculation::NormalPersistentAreaDuration},

			// AND HOW FAST THE CLASS RESOURCE IS GAINED, at 100. Ruled
			// 2026-10-07: its two rows are `increased`, +20 to +40 and -30 to
			// -50, so with no base every gain a player made would be scaled by
			// nought.
			{FName(UCataclysmAbilitySystemComponent::ClassResourceGenerationStat),
			 UCataclysmAbilitySystemComponent::NormalClassResourceGeneration},

			// AND HOW FAST A PAYMENT OF LEECH ARRIVES, at 100. Ruled 2026-10-07:
			// its one row is a `more` of -50, so with no base the rate would be
			// nought and every payment would be made at the slowest rate.
			{FName(UCataclysmLeech::PayoutRateStat),
			 UCataclysmLeech::NormalPayoutRate},

			// AND HOW LONG A LASTING HARMFUL EFFECT ON THE CHARACTER RUNS, at 100
			// for normal. Issue #1033. The THIRD stat of this shape and it meets the
			// same rule the two above do: no affix grants it, nothing scales it, no
			// class differs on it, and two passive nodes of one tree are its only
			// sources.
			//
			// A BASE IS LOAD-BEARING HERE IN A WAY IT IS NOT FOR A BONUS. Both rows
			// that move it are `increased`, so with no base under them the stat
			// would resolve to zero and every stun and every burn in the game would
			// end the instant it landed. Issue #1025 records exactly that failure
			// happening to the conversion window.
			{FName(UCataclysmDebuffs::DurationStat),
			 UCataclysmDebuffs::NormalDuration},

			// AND HOW LONG A STAGGER THIS CHARACTER APPLIES RUNS, at 100 for normal.
			// Issue #45. The FOURTH stat of this shape, and it meets the same rule:
			// no affix grants it, nothing scales it, no class differs on it, and one
			// enchantment is its only source.
			//
			// THE ENTRY ABOVE IS ITS MIRROR AND NOT ITS DUPLICATE. That one is how
			// long a harmful effect put ON this character runs; this one is how long
			// a stagger this character applies to SOMEONE ELSE runs. Both scale one
			// stagger's duration, from opposite ends, and they multiply.
			//
			// WITHOUT THIS THE STAT IS ZERO FOR EVERY PLAYER AND NO PLAYER STAGGERS
			// ANYTHING. The attribute set's constructor states 100, and that is not
			// enough: `ApplyTo` resolves every stat this class's map names, `BaseFor`
			// answers zero for a stat no class line names, and the resolved zero is
			// written over the constructor's 100. `ApplyStagger` then scales by
			// zero and refuses. The enemy-side tests cannot see this, because a
			// spawned creature's attributes are never put through `ApplyTo`.
			{FName(UCataclysmSkillEffects::StaggerDurationStat),
			 UCataclysmSkillEffects::NormalStaggerDuration},
		};

		// AND HOW LARGE THE CRIPPLE AND WEAKEN THIS CHARACTER APPLIES ARE, at
		// 100 for normal. Issue #1767. The FIFTH and SIXTH stats of this shape,
		// meeting the same rule as the four above: no affix grants them, nothing
		// scales them, no class differs on them, and one passive node each is
		// their only source.
		//
		// WITHOUT THIS EVERY PLAYER APPLIES CRIPPLE AND WEAKEN AT ZERO, which is
		// worse than the stat not existing. `ApplyTo` resolves every stat
		// `StatToAttribute` names, `BaseFor` answers zero for a stat no class
		// line names, the resolved zero is written over the 100 the attribute
		// set's constructor states, and `UCataclysmAilments::Application`
		// multiplies the magnitude by zero. The entry above this one records the
		// same failure for `stagger_duration` and the two before it for
		// `damage_taken`; this is the fourth time that chain has caught someone.
		//
		// DERIVED FROM THE AILMENT TABLE RATHER THAN TYPED OUT, which is what
		// every include comment at the top of this file asks for. The names
		// already exist on the kind rows as `MagnitudeStat`, so naming them here
		// would be a third spelling. It also makes the rule structural: a third
		// ailment given a magnitude stat gets its base without anyone
		// remembering to come here, which is the step that was missed.
		for (const FCataclysmAilmentKind& Kind : UCataclysmAilments::Kinds())
		{
			if (Kind.MagnitudeStat)
			{
				Built.Add(FName(Kind.MagnitudeStat),
						  UCataclysmAilments::NormalMagnitude);
			}
		}

		return Built;
	}();

	return Map;
}

FString UCataclysmPlayerClassStats::ChosenClass()
{
	const FString Asked = CVarPlayerClass.GetValueOnGameThread();

	// FALLING BACK TO StartingClassName AND NOT TO DefaultClassName. Someone
	// typing `Cataclysm.PlayerClass ""` should get the class a character starts
	// on, not the shared line every class inherits stats from -- that line has
	// no armour, no resistance, no block, no flat damage reduction and no leech,
	// and a character sitting on it loses the fight the sandbox puts in front of
	// them. Issue #806. Naming `Default` outright still works and is still a
	// legitimate thing to ask for.
	return Asked.IsEmpty() ? StartingClassName : Asked;
}

FString UCataclysmPlayerClassStats::ClassFor(const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
											FName CreationDamageType)
{
	const FString Asked = CVarPlayerClass.GetValueOnGameThread();
	if (!Asked.IsEmpty())
	{
		return Asked;
	}

	// EVERY CLASS TREE THE POINTS ARE IN, WITH ITS POINTS AND WHERE ITS FIRST NODE STANDS. A node no class tree holds
	// (none today; the empire tree is a table of its own) is left out.
	TMap<FString, TPair<int32, int32>> Spent;
	if (NodeTable)
	{
		for (int32 Index = 0; Index < Allocation.Nodes.Num(); ++Index)
		{
			const FCataclysmSpentNode& Node = Allocation.Nodes[Index];
			if (Node.Points <= 0)
			{
				continue;
			}
			const FString Tree = UCataclysmPassiveTree::TreeOf(NodeTable, Node.Node);
			if (Tree.IsEmpty())
			{
				continue;
			}
			TPair<int32, int32>& Entry = Spent.FindOrAdd(Tree, TPair<int32, int32>(0, Index));
			Entry.Key += Node.Points;
		}
	}
	FString Best;
	int32 BestPoints = 0;
	int32 BestFirst = MAX_int32;
	for (const TPair<FString, TPair<int32, int32>>& Each : Spent)
	{
		if (Each.Value.Key > BestPoints || (Each.Value.Key == BestPoints && Each.Value.Value < BestFirst))
		{
			Best = Each.Key;
			BestPoints = Each.Value.Key;
			BestFirst = Each.Value.Value;
		}
	}
	if (!Best.IsEmpty())
	{
		return Best;
	}

	const TArray<FName>& Classes = UCataclysmCharacterCreation::ClassesFor(CreationDamageType);
	return Classes.Num() > 0 ? Classes[0].ToString() : StartingClassName;
}

int32 UCataclysmPlayerClassStats::ChosenLevel()
{
	// CLAMPED RATHER THAN REFUSED, because this is a console variable a person
	// types at and a nonsensical one should still leave a playable character.
	// Level 0 would resolve every per-level term to minus one level's worth.
	return FMath::Clamp(CVarPlayerLevel.GetValueOnGameThread(), 1,
						UCataclysmClassStats::MaxLevel);
}

int32 UCataclysmPlayerClassStats::ApplyTo(
	UAbilitySystemComponent* AbilitySystem,
	const UDataTable* ClassTable,
	const FString& ClassName, int32 Level,
	const TMap<FName, TArray<FCataclysmStatModifier>>* Modifiers,
	ECataclysmPoolFill PoolFill,
	const TMap<FName, float>* BaseOverrides)
{
	if (!AbilitySystem || !ClassTable)
	{
		return 0;
	}

	int32 Written = 0;

	// WHAT EVERY STAT WAS WORKED OUT FROM, KEPT FOR THE SKILLS. Issue #943.
	//
	// A modifier naming a required tag cannot be judged here, because a
	// character sheet has no skill in hand, so it contributes nothing below.
	// Keeping the base and the modifier list is what lets a skill work the stat
	// out again with its own tags, through
	// `UCataclysmAbilitySystemComponent::StatForSkill`. Before this both were
	// local variables that went out of scope, and every scoped modifier in the
	// game was discarded and never seen again.
	TMap<FName, FCataclysmStatInputs> Inputs;

	// RESOLVING ONE STAT, USED BY ALL THREE PASSES BELOW. `Extras` are modifiers
	// the caller wants applied on top of whatever `Modifiers` holds for the
	// stat, and are only ever what the character's attributes contribute: one
	// summed increase for a stat `game/Data/Attributes.csv` scales, or one
	// tag-scoped increase per row of `game/Data/MinionScaling.csv` for a minion
	// stat (issue #340), whose rows require different tags and cannot be summed.
	const auto Resolve = [&](const FString& Stat,
							 TConstArrayView<FCataclysmStatModifier> Extras,
							 FCataclysmStatBreakdown& OutBreakdown) -> float
	{
		// BaseFor falls back to the shared Default line when the class does not
		// name the stat, and to zero when neither does. Zero is the right answer
		// there and not a failure: most classes leave most stats alone, and a
		// Ritualist really does have no armour.
		float Base = UCataclysmClassStats::BaseFor(
			ClassTable, ClassName, Stat, Level);

		// AND A BASE THE ENGINE STATES IN C++, for a stat no class line should
		// name. Issue #1025. See `EngineSuppliedBases` in the header for why
		// there is a third place a base can come from at all.
		//
		// UNCONDITIONAL RATHER THAN ONLY WHEN THE CLASS TABLE IS SILENT, because
		// BaseFor cannot tell "no row names it" from "a row names it as zero",
		// and because no class line may name any of these anyway:
		// `Cataclysm.PlayerStats.EveryClassStatDrivesAnAttribute` fails if one
		// does. Making it conditional would need a reading BaseFor cannot give,
		// to guard against a case that test already forbids.
		if (const float* Stated = EngineSuppliedBases().Find(FName(*Stat)))
		{
			Base = *Stated;
		}

		// A SUPPLIED BASE REPLACES THE CLASS LINE RATHER THAN ADDING TO IT, for
		// a stat no class line can state. Attack speed was the first: a
		// character's swing rate comes from the weapons it holds, and two
		// weapons average their rates, which neither the class table nor the
		// modifier pipeline can express. The eight primary attributes are the
		// others, and for the same reason -- a class line cannot state how many
		// points a particular character has spent. See the header for why attack
		// damage deliberately does not use this.
		if (BaseOverrides)
		{
			if (const float* Supplied = BaseOverrides->Find(FName(*Stat)))
			{
				Base = *Supplied;
			}
		}

		OutBreakdown = FCataclysmStatBreakdown();
		OutBreakdown.Base = Base;
		OutBreakdown.Final = Base;

		TArray<FCataclysmStatModifier> ForStat;
		if (Modifiers)
		{
			if (const TArray<FCataclysmStatModifier>* Found =
					Modifiers->Find(FName(*Stat)))
			{
				ForStat = *Found;
			}
		}
		ForStat.Append(Extras.GetData(), Extras.Num());
		if (ForStat.IsEmpty())
		{
			return Base;
		}

		// COLOSSUS ETERNAL'S "YOUR INCREASES TO MAXIMUM HP COUNT TWICE", V3b, ruled 2026-11-25: while the flag holds,
		// unconditioned and with no tags, every increase on `max_health` is entered twice, the attributes' included,
		// each with its own scope and condition. Flat additions and "more" multipliers are entered once. Here, before
		// the list is recorded, so the live maximum `StatForSkill` works out reads the same doubled list.
		if (Modifiers && Stat == TEXT("max_health"))
		{
			const TArray<FCataclysmStatModifier>* Flag =
				Modifiers->Find(FName(UCataclysmAbilitySystemComponent::MaxHealthIncreasesCountTwiceStat));
			if (Flag && UCataclysmStatPipeline::Evaluate(0.0f, *Flag, FGameplayTagContainer()).Final > 0.0f)
			{
				const int32 Held = ForStat.Num();
				for (int32 Index = 0; Index < Held; ++Index)
				{
					if (ForStat[Index].Bucket == ECataclysmStatBucket::Increased)
					{
						const FCataclysmStatModifier Again = ForStat[Index];
						ForStat.Add(Again);
					}
				}
			}
		}

		// KEPT SO A SKILL CAN WORK THIS OUT AGAIN WITH ITS OWN TAGS. Issue #943.
		//
		// ONLY A STAT THAT HAS MODIFIERS IS RECORDED. With none the pipeline
		// returns the base, which is exactly what the attribute below ends up
		// holding, so `StatForSkill` falling back to the attribute gives the
		// same answer and the map stays small.
		//
		// THE WHOLE LIST, INCLUDING THE MODIFIERS THE LINE BELOW IS ABOUT TO
		// DISCARD. Those are the scoped ones, and they are the only reason this
		// exists.
		FCataclysmStatInputs& Recorded = Inputs.FindOrAdd(FName(*Stat));
		Recorded.Base = Base;
		Recorded.Modifiers = ForStat;

		// THE THREE-BUCKET PIPELINE, NOT ADDITION. A gear affix can be flat or
		// increased, and the design's whole damage model is
		// (base + flat) x (1 + increases) x more, so adding the numbers up here
		// would give a different answer from the one every skill already uses.
		//
		// AN EMPTY TAG CONTAINER, AND THAT IS THE POINT OF PASSING ONE. A stat
		// on the character sheet has no skill in hand, so a modifier scoped to
		// something -- "increased damage against Demons" -- must not apply.
		// UCataclysmStatPipeline::ModifierApplies is what enforces that; only
		// globally scoped modifiers survive an empty container.
		OutBreakdown = UCataclysmStatPipeline::Evaluate(
			Base, ForStat, FGameplayTagContainer());
		return OutBreakdown.Final;
	};

	// PASS ONE: THE EIGHT PRIMARY ATTRIBUTES, BEFORE ANYTHING THEY SCALE.
	//
	// THE ORDER IS THE WHOLE REASON THIS IS TWO PASSES. Every one of the eight
	// scales other stats through game/Data/Attributes.csv, so an attribute
	// resolved after the stat it scales contributes nothing at all -- and
	// nothing would report an error, because the stat would simply come out at
	// its base. StatToAttribute is a TMap and its order is a hash order, so
	// relying on it would make the answer depend on where a name happens to
	// land. Issues #50 and #897.
	//
	// GEAR REACHES THEM HERE, and that is what makes the eight attribute
	// affixes work: `docs/Cataclysm_GDD_v2.md` says "Gear does not grant
	// attribute points. It increases the attribute the character already has",
	// so the spent points arrive as the base through BaseOverrides and the
	// affixes arrive as increases through Modifiers, exactly like any other stat.
	//
	// AND FULL LANTERN'S +10 TO EACH, WHILE THE FERVOUR BAR IS FULL: "+10 to all attributes when at maximum Fervour"
	// (the First Vow's first option, the Soul Collector tree's slice 5, 2026-12-20). A flat amount beside the spent
	// points, so the character's increases to an attribute multiply it as they multiply the points, and it reaches
	// everything that attribute reaches. Judged here because an attribute is worked out only here, with no conditions;
	// `ACataclysmPlayerCharacter::OnClassResourceChanged` builds the line again when the bar fills or stops being full.
	float FullLantern = 0.0f;
	if (Modifiers)
	{
		if (const TArray<FCataclysmStatModifier>* Rows =
				Modifiers->Find(FName(UCataclysmAbilitySystemComponent::AttributesAtFullFervourStat)))
		{
			const UCataclysmAbilitySystemComponent* Cataclysm = Cast<UCataclysmAbilitySystemComponent>(AbilitySystem);
			if (Cataclysm && Cataclysm->FervourBarIsFull())
			{
				FullLantern = FMath::Max(0.0f, UCataclysmStatPipeline::Evaluate(0.0f, *Rows, FGameplayTagContainer()).Final);
			}
		}
	}
	FCataclysmStatModifier FullLanternAdds;
	FullLanternAdds.Bucket = ECataclysmStatBucket::Flat;
	FullLanternAdds.Source = ECataclysmModifierSource::PassiveKeystone;
	FullLanternAdds.Value = FullLantern;

	FCataclysmAttributeValues Attributes;
	const TArray<FString> AttributeNames = FCataclysmAttributePoints::Names();
	for (const FString& Name : AttributeNames)
	{
		const FGameplayAttribute* Attribute = StatToAttribute().Find(Name);
		if (!Attribute || !AbilitySystem->HasAttributeSetForAttribute(*Attribute))
		{
			continue;
		}

		FCataclysmStatBreakdown Breakdown;
		const float Value = Resolve(Name,
									FullLantern > 0.0f
										? TConstArrayView<FCataclysmStatModifier>(&FullLanternAdds, 1)
										: TConstArrayView<FCataclysmStatModifier>(),
									Breakdown);
		Attributes.SetIn(Name, Value);
		AbilitySystem->SetNumericAttributeBase(*Attribute, Value);
		++Written;
	}

	// WHAT THE CHARACTER'S HEALTH IS NOW, BEFORE ANY MAXIMUM IS WRITTEN, so it can be given back below. 2026-12-21.
	//
	// PASS TWO WRITES A MAXIMUM HEALTH THAT IS NOT THE FINISHED ONE: the mana Water to Blood converts and the rows that
	// read the character's state are added after it. `UCataclysmVitalAttributeSet::PostAttributeChange` lowers health to
	// any lowered maximum (issue #2190), so health standing above the unfinished one was lost at every item changed and
	// every point spent.
	//
	// ONLY UP TO THE FINISHED MAXIMUM, so a refresh that really lowers it still lowers health, and only for a character
	// already in play, because one arriving is filled below.
	const FGameplayAttribute Health = UCataclysmVitalAttributeSet::GetHealthAttribute();
	const float HealthBefore =
		PoolFill == ECataclysmPoolFill::LeaveAsTheyAre && AbilitySystem->HasAttributeSetForAttribute(Health)
			? AbilitySystem->GetNumericAttribute(Health)
			: 0.0f;
	const auto GiveBackHealth = [AbilitySystem, &Health, HealthBefore]()
	{
		if (HealthBefore <= 0.0f)
		{
			return;
		}
		const float Kept = FMath::Min(
			HealthBefore, AbilitySystem->GetNumericAttribute(UCataclysmVitalAttributeSet::GetMaxHealthAttribute()));
		if (AbilitySystem->GetNumericAttribute(Health) < Kept)
		{
			AbilitySystem->SetNumericAttributeBase(Health, Kept);
		}
	};

	// PASS TWO: EVERY OTHER STAT, WITH WHAT THE ATTRIBUTES CONTRIBUTE.
	const UDataTable* AttributeTable = LoadAttributeTable();

	for (const TPair<FString, FGameplayAttribute>& Pair : StatToAttribute())
	{
		if (AttributeNames.Contains(Pair.Key))
		{
			continue;   // already written by pass one
		}

		// THE CHECK IS NOT OPTIONAL. Writing to an attribute whose set the
		// component does not hold raises an engine ensure rather than failing
		// quietly. The player's component holds all five of these sets, but a
		// test may build one that does not.
		if (!AbilitySystem->HasAttributeSetForAttribute(Pair.Value))
		{
			continue;
		}

		// WHAT THE CHARACTER'S ATTRIBUTES ARE WORTH TO THIS STAT, in the
		// increased bucket alongside every gear increase. Returns false when no
		// attribute touches the stat at all, which is most of them.
		FCataclysmStatModifier FromAttributes;
		const bool bAttributesApply =
			UCataclysmClassStats::AttributeModifierForValues(
				AttributeTable, Attributes, Pair.Key, FromAttributes);

		FCataclysmStatBreakdown Breakdown;
		const float Value = Resolve(
			Pair.Key,
			bAttributesApply
				? TConstArrayView<FCataclysmStatModifier>(&FromAttributes, 1)
				: TConstArrayView<FCataclysmStatModifier>(),
			Breakdown);

		// THE ATTACK DAMAGE BRACKET IS REMEMBERED, and only that one. Issue
		// #895. A finished attribute has its increases already applied and no
		// longer visible, and the eight conditional damage stats have to join
		// that same bracket rather than becoming a second multiplier. A hit
		// cannot reopen a bracket it cannot see.
		//
		// DIVIDED BY 100 BECAUSE THE TWO SIDES USE DIFFERENT UNITS, and passing
		// the figure across unchanged was issue #963. `SumOfIncreases` is in
		// percentage points -- 125 for +125% -- and every reader of
		// `GetAttackDamageIncreases` treats the answer as a fraction. Without
		// this the stored figure was a hundred times too large, and the eight
		// increased-damage-against-a-type affixes were worth a few percent of
		// what they say.
		if (Pair.Key == FString(UCataclysmItemModifiers::AttackDamageStat))
		{
			if (UCataclysmAbilitySystemComponent* Cataclysm =
					Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
			{
				Cataclysm->SetAttackDamageIncreases(
					Breakdown.SumOfIncreases / 100.0f);
			}
		}

		AbilitySystem->SetNumericAttributeBase(Pair.Value, Value);
		++Written;
	}

	// PASS THREE: THE STATS NO ATTRIBUTE EXISTS FOR. Issue #898.
	//
	// WHY THERE ARE ANY. `game/Data/Affixes.csv` grants `minion_damage`,
	// `minion_health` and `minion_attack_speed`, and no gameplay attribute for
	// any minion stat exists anywhere in the project. Both passes above are
	// driven by `StatToAttribute()`, so these three were resolved by nothing and
	// reached nothing: four authored affixes that did exactly nothing, and a
	// player who found them got no benefit and no message.
	//
	// RECORDED RATHER THAN WRITTEN, because there is no attribute to write to.
	// `Resolve` puts the stat's modifiers into `Inputs`, and a minion asks for
	// them through `UCataclysmAbilitySystemComponent::IncreasesForStat`. Only a
	// stat that actually has modifiers is recorded, which the lambda already
	// ensures, so a character with no minion gear gains no entries.
	//
	// THE INCREASES ARE WHAT IS WANTED, NOT THE VALUE, AND THAT IS WHY NO BASE
	// IS MISSING HERE. These three stats have no base and can have none: a
	// minion's damage, health and attack interval come from its own row in
	// `game/Data/MinionTypes.csv`, raised by its summoner's level. The summoner's
	// gear adds increases to that figure rather than supplying one.
	//
	// AND THE SUMMONER'S ATTRIBUTES ADD THEIRS, SINCE ISSUE #340: the third of
	// the three channels the decision of 2026-08-06 (issue #209) allows. Each
	// row of `game/Data/MinionScaling.csv` naming the stat becomes one increase
	// requiring the row's tag -- Spirit for a `Minion.Creature`, Agility for a
	// `Minion.Machine`, one percent a point -- worked out from the RESOLVED
	// attributes pass one wrote, so gear that increases Spirit raises a minion
	// too. Ruled 2026-11-02 by the coordinating session under the owner's
	// delegation: the resolved value and not the spent points, in the increased
	// bucket beside gear's increased minion damage, adding to it rather than
	// multiplying it. A minion asks with its own type tags, which is what keeps
	// Agility off an imp; `UCataclysmStatPipeline::ModifierApplies` decides.
	//
	// AND `mana_on_hit` SINCE ISSUE #1791, which is not a minion's and is read
	// for something else. The basic attack's mana on hit is its slot's own
	// figure, so this stat has no value to hold either. What is recorded for it
	// is a removal, and `UCataclysmSkillTemplate::ApplyManaOnHit` asks for that
	// through `UCataclysmAbilitySystemComponent::IsStatRemoved`.
	//
	// A NAMED LIST RATHER THAN "EVERY STAT WITH NO ATTRIBUTE". Nothing validates
	// the `Stat` column of an affix row against a vocabulary, so deriving this
	// from whatever the character happens to carry would turn a misspelling into
	// a stat, silently. Adding a name is a decision somebody makes rather than a
	// side effect of a typo.
	//
	// THE LIST MOVED OUT OF THIS FUNCTION FOR ISSUE #1733, because three other
	// places need the same three names and were each keeping their own copy. It
	// is `StatsWithNoAttribute()` now, and its header says what the exemption
	// promises and what keeps the promise.
	const UDataTable* MinionScalingTable = LoadMinionScalingTable();
	for (const FString& Stat : StatsWithNoAttribute())
	{
		TArray<FCataclysmStatModifier> FromMinionScaling;
		UCataclysmClassStats::MinionScalingModifiersForValues(
			MinionScalingTable, Attributes, Stat, FromMinionScaling);

		FCataclysmStatBreakdown Breakdown;
		Resolve(Stat, FromMinionScaling, Breakdown);
	}

	// AND THE INPUTS GO ACROSS, SO A SKILL CAN ASK AGAIN. Issue #943.
	//
	// HERE RATHER THAN AFTER THE POOLS, because the pools are skipped entirely
	// for a character already in play -- the early return just below -- and a
	// character that swapped a helmet needs its scoped modifiers refreshed just
	// as much as one arriving in the world does.
	//
	// WHOLESALE, NOT MERGED. This is the character's whole standing stat line;
	// a stat that no longer has any modifier must lose its entry rather than
	// keep the one from before the gear came off.
	if (UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		// THE AURAS ARE NOT ASKED YET: their reservation is a percentage of a maximum (issue #3021), and Water to Blood
		// and the live maximum health below still move both. `RepriceAuraReservations` is called after them.
		Cataclysm->SetStatInputs(MoveTemp(Inputs), /*bRepriceAuras=*/false);
	}

	// AND A PLAYER'S WALKING SPEED IS WORKED OUT AGAIN, FROM THE LINE JUST STORED. Issue #2359.
	//
	// THE PASSES ABOVE WRITE THE MOVEMENT SPEED ATTRIBUTE BEFORE THE LINE IS STORED. That write tells the pawn
	// (`ACataclysmPlayerCharacter::OnMovementSpeedChanged`), which asks the stat pipeline, and the component then
	// still holds the line of the refresh before. So the walking speed was one refresh late: a player who put on
	// boots, spent a point or walked into a rule's slow kept the old speed until health or something else moved.
	// Asking once more here, after `SetStatInputs`, is the same answer the Water to Blood flag below was given.
	//
	// NOTHING FOR ANYTHING THAT IS NOT A PLAYER'S PAWN. The avatar is read directly, so a component whose actor
	// information was never set -- many tests build one -- answers null and not a failed check; a bare actor, a
	// creature or a minion fails the cast.
	if (ACataclysmPlayerCharacter* Walker =
			Cast<ACataclysmPlayerCharacter>(AbilitySystem->GetAvatarActor_Direct()))
	{
		Walker->RefreshMovementSpeed();
	}

	// AND A CHARACTER THAT TRADED ITS MANA POOL FOR HEALTH HAS THE TWO SWAPPED
	// OVER. Issue #1067. The Masochist's Water to Blood: "You no longer have a
	// mana pool. All maximum mana is converted into added maximum health."
	//
	// AFTER BOTH STATS ARE RESOLVED AND BEFORE THE POOLS ARE FILLED, and both
	// halves of that are load-bearing. Doing it earlier would move a figure that
	// the increases and More multipliers had not finished with; doing it later
	// would fill health to the unconverted maximum and then clamp it back down,
	// which is the same ordering trap the pools already carry a comment about.
	//
	// AFTER `SetStatInputs`, so the flag is asked of a component that already
	// holds this character's finished stat line. Asking before it would read
	// whatever the previous refresh left behind.
	//
	// THE MANA MAXIMUM GOES TO ZERO RATHER THAN BEING REDUCED, because a More
	// multiplier cannot reach zero -- the pipeline floors a Less one at -99 --
	// and "no longer have a mana pool" is not ninety-nine per cent less. A
	// removal can reach zero since issue #1791, and is not used here: the
	// conversion needs the resolved maximum in hand before it is zeroed.
	float ConvertedToHealth = 0.0f;
	if (UCataclysmSkillTemplate::ManaPoolBecomesHealth(AbilitySystem))
	{
		const FGameplayAttribute MaxHealth =
			UCataclysmVitalAttributeSet::GetMaxHealthAttribute();
		const FGameplayAttribute MaxMana =
			UCataclysmVitalAttributeSet::GetMaxManaAttribute();

		if (AbilitySystem->HasAttributeSetForAttribute(MaxHealth)
			&& AbilitySystem->HasAttributeSetForAttribute(MaxMana))
		{
			const float Converted = AbilitySystem->GetNumericAttribute(MaxMana);
			if (Converted > 0.0f)
			{
				AbilitySystem->SetNumericAttributeBase(
					MaxHealth,
					AbilitySystem->GetNumericAttribute(MaxHealth) + Converted);
				AbilitySystem->SetNumericAttributeBase(MaxMana, 0.0f);
				ConvertedToHealth = Converted;

				// AND THE MANA THE CHARACTER WAS STANDING ON GOES WITH IT,
				// whether or not the pools are about to be filled. A character
				// that took this option mid-fight would otherwise keep whatever
				// mana it had in a pool whose maximum is now zero, and nothing
				// clamps current mana down until something else writes it.
				AbilitySystem->SetNumericAttributeBase(
					UCataclysmVitalAttributeSet::GetManaAttribute(), 0.0f);
			}
		}
	}

	// AND A CHARACTER WHOSE MAXIMUM MANA IS REMOVED HAS NO MANA TO STAND ON.
	// Issue #1791. "Your maximum mana is reduced to zero" takes the maximum to
	// nothing through the pipeline, like any removal, in pass two above. The
	// mana the character already holds is another matter: nothing lowers a
	// current pool when its maximum falls, and issue #1757 ruled that deliberate
	// -- a pool already filled is not taken away by a lowered ceiling. So a
	// character putting this on mid-fight would keep, and could spend, the mana
	// it had.
	//
	// THE ONE EXCEPTION TO THAT RULING, AND KEYED ON THE REMOVAL RATHER THAN ON
	// THE MAXIMUM READING ZERO, so a gear swap that only lowers the maximum still
	// leaves the pool as #1757 says. A sentence saying the pool is gone is not a
	// lowered ceiling, which is the reason Water to Blood empties mana above.
	//
	// BEFORE THE EARLY RETURN BELOW, because a character already in play is the
	// case this exists for; one arriving in the world is filled to a maximum of
	// nothing anyway. AFTER `SetStatInputs`, for the reason the block above gives.
	if (const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		const FGameplayAttribute Mana =
			UCataclysmVitalAttributeSet::GetManaAttribute();
		if (AbilitySystem->HasAttributeSetForAttribute(Mana)
			&& Cataclysm->IsStatRemoved(FName(TEXT("max_mana")),
										FGameplayTagContainer()))
		{
			AbilitySystem->SetNumericAttributeBase(Mana, 0.0f);
		}

		// AND THE ENERGY SHIELD, FOR THE SAME REASON: "You have no energy shield" (For the Horde, the owner's
		// Ritualist tree edit of 2026-12-20) says the pool is gone, which a lowered ceiling alone would not do.
		const FGameplayAttribute Shield =
			UCataclysmVitalAttributeSet::GetEnergyShieldAttribute();
		if (AbilitySystem->HasAttributeSetForAttribute(Shield)
			&& Cataclysm->IsStatRemoved(FName(TEXT("max_energy_shield")),
										FGameplayTagContainer()))
		{
			AbilitySystem->SetNumericAttributeBase(Shield, 0.0f);
		}
	}

	// AND MAXIMUM HEALTH IS WORKED OUT AGAIN WITH THE CHARACTER'S STATE. Issue
	// #1815: "Each active minion reduces your maximum HP by 3%-6%". The fold in
	// pass two had no state, so a row sized by the minions held was worth
	// nothing there. `RefreshLiveMaximumHealth` asks the whole line again and
	// adds back what Water to Blood converted, which is why that amount is
	// handed over first.
	//
	// BEFORE THE EARLY RETURN, so a helmet swapped with minions out never shows
	// the unreduced maximum, and before the pools fill, so a character arriving
	// fills to the live one.
	if (UCataclysmAbilitySystemComponent* Live =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		Live->SetConvertedManaToHealth(ConvertedToHealth);

		// HEALTH IS GIVEN BACK ON BOTH SIDES OF IT: before, so a row that reads the share of health held reads the share
		// the character had, and after, because the live maximum can be the higher of the two. BEFORE THE AURAS ARE ASKED,
		// which hold health to what they leave.
		GiveBackHealth();
		Live->RefreshLiveMaximumHealth();
		GiveBackHealth();

		// AND WHAT HELD AURAS RESERVE IS ASKED AGAIN, ruled 2026-11-27 by the coordinating session: "reprice auras
		// LIVE, as Fervour reserves are". Gear put on or taken off and a point spent move the reduction stats, up or
		// down. AFTER THE STAT LINE AND BOTH MAXIMA ARE WRITTEN, so it reads this refresh's figures, and BEFORE THE
		// EARLY RETURN, because a character already in play is the case it exists for.
		Live->RepriceAuraReservations();
	}

	// A CHARACTER ALREADY IN PLAY KEEPS ITS POOLS WHERE THEY ARE. Filling
	// them below is right for a character arriving in the world and is a free
	// heal for one that only changed a helmet. See ECataclysmPoolFill.
	if (PoolFill == ECataclysmPoolFill::LeaveAsTheyAre)
	{
		return Written;
	}

	// THE POOLS COME LAST, AND THAT IS THE WHOLE REASON THIS IS TWO STEPS.
	// UCataclysmVitalAttributeSet clamps current health to maximum health, so a
	// character whose current health was filled before its maximum was raised
	// would be clamped straight back to the placeholder 100 and none of the
	// above would show on screen.
	const TPair<FGameplayAttribute, FGameplayAttribute> Pools[] = {
		{UCataclysmVitalAttributeSet::GetHealthAttribute(),
		 UCataclysmVitalAttributeSet::GetMaxHealthAttribute()},
		{UCataclysmVitalAttributeSet::GetManaAttribute(),
		 UCataclysmVitalAttributeSet::GetMaxManaAttribute()},
		{UCataclysmVitalAttributeSet::GetEnergyShieldAttribute(),
		 UCataclysmVitalAttributeSet::GetMaxEnergyShieldAttribute()},
	};

	for (const TPair<FGameplayAttribute, FGameplayAttribute>& Pool : Pools)
	{
		if (!AbilitySystem->HasAttributeSetForAttribute(Pool.Key))
		{
			continue;
		}

		AbilitySystem->SetNumericAttributeBase(
			Pool.Key, AbilitySystem->GetNumericAttribute(Pool.Value));
	}

	// AND HEALTH ONLY TO WHAT IS NOT RESERVED. Issue #1833, ruled 2026-09-30. A
	// character arriving with "80%-99% of your health is reserved" arrives at
	// the unreserved maximum, not full.
	if (UCataclysmAbilitySystemComponent* Holding =
			Cast<UCataclysmAbilitySystemComponent>(AbilitySystem))
	{
		Holding->HoldHealthToUnreserved();
	}

	return Written;
}
