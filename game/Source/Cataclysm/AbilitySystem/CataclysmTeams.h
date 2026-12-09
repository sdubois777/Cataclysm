// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "GenericTeamAgentInterface.h"
#include "CataclysmTeams.generated.h"

/**
 * Which side something is on.
 *
 * The numbers are team identifiers, not an ordering, and they are what
 * `FGenericTeamId` stores. 255 is the engine's `FGenericTeamId::NoTeam` and is
 * deliberately not listed here: "no side" is the absence of a value rather than
 * a third side, and `UCataclysmTeams::TeamOf` returns `FGenericTeamId::NoTeam`
 * for anything that has not been given one.
 */
UENUM(BlueprintType)
enum class ECataclysmTeam : uint8
{
	/** The player, a second player in a co-operative session, and their summons. */
	Players = 0,

	/** Everything a dungeon spawns to fight them. */
	Monsters = 1,
};

/**
 * Which side an actor is on, and how two sides regard each other.
 *
 * WHY THE ENGINE'S OWN MECHANISM RATHER THAN A NEW ONE. `IGenericTeamAgentInterface`
 * and `FGenericTeamId` live in `AIModule`, which this project already depends on
 * for click-to-move. Using them means `UAIPerceptionComponent`, `AAIController`
 * and the environment query system all understand this project's sides without
 * being told, which matters because the enemy behaviour of issue #163 is the
 * next thing to be built on top of this.
 *
 * WHY NOT LYRA'S SHAPE. Epic's own Lyra sample does not use the generic
 * interface; it declares `ILyraTeamAgentInterface` and a `ULyraTeamSubsystem`
 * that owns team assignment. That extra machinery pays for itself when a game
 * mode assigns teams at runtime, drives team-based spawn points, and scores per
 * team. None of that exists here: there are two sides, they are fixed, and a
 * character is born onto one. A subsystem would be a layer with nothing in it.
 *
 * THREE ATTITUDES, NOT TWO. `ETeamAttitude` has Friendly, Neutral and Hostile.
 * Lyra collapses this to same-team or different-team. Keeping all three means a
 * neutral actor -- a shrine, a destructible barrel, a town guard -- can be added
 * later without every caller changing shape. Nothing in the project is neutral
 * today, and `AttitudeBetween` returns Neutral only when it is asked about a
 * null actor.
 *
 * MADNESS IS NOT A THIRD SIDE. The design's Madness debuff says "the enemy
 * attacks anything nearby, friend or foe, for 3 seconds". That is expressed here
 * as an attitude override, not as a change of team: while an actor carries
 * `Status.Debuff.Madness`, it is hostile to everything except itself, and everything is
 * hostile to it, so its neighbours fight back. Path of Exile's Conversion Trap
 * is the nearest shipped mechanic to the alternative -- it moves a monster onto
 * the caster's side for a duration -- and it is deliberately not what this is.
 * Madness removes a side rather than switching one.
 *
 * WHAT HAVING NO TEAM MEANS: HOSTILE, NOT NEUTRAL, and that is a deliberate
 * choice of failure mode. An enemy class that forgets to set its team is still
 * something the player can kill; the alternative makes it silently invulnerable
 * and immune to every skill, which is far harder to notice. Note this is the
 * opposite of the engine's own default solver, which treats two actors that both
 * have no team as equal and therefore friendly -- so this class does not use
 * `FGenericTeamId::GetAttitude`.
 */
UCLASS()
class CATACLYSM_API UCataclysmTeams : public UObject
{
	GENERATED_BODY()

public:
	/** The team identifier for one of this project's sides. */
	static FGenericTeamId IdFor(ECataclysmTeam Team)
	{
		return FGenericTeamId(static_cast<uint8>(Team));
	}

	/**
	 * Which side an actor is on, or `FGenericTeamId::NoTeam`.
	 *
	 * FOLLOWS THE OWNER CHAIN, which is what puts a thing a character made on
	 * that character's side without the thing having to know about teams.
	 * `ACataclysmGroundZone` is the case that needs it: a patch of burning
	 * ground has no ability system and no team of its own, and it is passed as
	 * the instigator when it sweeps for who is standing in it.
	 *
	 * The engine's `FGenericTeamId::GetTeamIdentifier` asks only the actor
	 * itself, so the walk is done here rather than relying on it.
	 */
	static FGenericTeamId TeamOf(const AActor* Actor);

	/**
	 * How the first actor regards the second.
	 *
	 * Neutral only when either is null. Otherwise Friendly or Hostile, by the
	 * rules in the class comment.
	 */
	static ETeamAttitude::Type AttitudeBetween(const AActor* Actor, const AActor* Other);

	/**
	 * Whether one actor is the other's owner, however many links away.
	 *
	 * Checked in both directions, so a summoner is not an enemy to its own
	 * minion any more than the minion is to the summoner.
	 */
	static bool SharesAnOwnerChain(const AActor* A, const AActor* B);

	/**
	 * Whether `Actor` is `Owner` or answers to it, however many links away: `Owner` is `Actor` itself or appears on
	 * `Actor`'s chain of command, `UCataclysmCommand::CommanderOf` followed at most `MostLinksOfCommand` times. False
	 * when either is null, and when the chain reaches a destroyed actor before `Owner`.
	 *
	 * THE CHAIN OF COMMAND AND NOT THE `GetOwner()` CHAIN. A minion, trap or gadget is spawned with its summoner as its
	 * owner (`ACataclysmMinion::Spawn`), but it is possessed by its AI controller as it spawns, and
	 * `APawn::PossessedBy` makes that controller its owner, so its owner chain never reaches the summoner.
	 * `CommanderOf` answers a minion's `Summoner` field instead, a thrall's owner, and nobody past a possessing
	 * controller. Written first with the owner chain, which counted no minion's kill at all; the first Unreal run of
	 * the ten rules' tests found it on 2026-12-03.
	 *
	 * ONE DIRECTION, UNLIKE `SharesAnOwnerChain`. "A kill made by anything the player owns" asks whether the killer
	 * answers to the player, never whether the player answers to the killer. A minion, trap or gadget answers to its
	 * summoner, and so does a minion one of the player's thralls made. The floor's hazard source answers to nobody, and
	 * an enemy's summon answers to that enemy, so neither answers true for the player.
	 *
	 * READ BY THE TEN DUNGEON FLOOR RULES THAT COUNT THE PLAYER'S KILLS, from Blood Gates to Mortal Decay. The project
	 * owner ruled on 2026-12-03 that kills by the player's minions, traps and gadgets count for all ten: "All ten
	 * count". See `docs/DECISIONS.md`.
	 */
	static bool IsOwnedBy(const AActor* Actor, const AActor* Owner);

	/** The `Status.Debuff.Madness` tag, requested by name. Invalid if the workbook drops it. */
	static FGameplayTag MadnessTag();

	/** Whether this actor currently carries the Madness tag. */
	static bool IsMaddened(const AActor* Actor);

	/**
	 * Whether two actors are on one side, as `AttitudeBetween` judges it WITHOUT
	 * ITS MADNESS STEP: one owns the other, however many links away, or both
	 * carry the same team.
	 *
	 * IT EXISTS FOR THE HEAL OF NEARBY ENEMIES ALONE, "On death all nearby
	 * enemies are healed for 10%-20% of their maximum HP", ruled 2026-10-01
	 * under the owner's delegation: "enemies" there means the dungeon's
	 * creatures, and madness changes whom a creature attacks, not whose side it
	 * is on. So a maddened player heals no thrall, imp or co-op player of their
	 * own. Since issue #3201 (2026-12-09) the row is "When your health falls
	 * below 50%, nearby enemies are healed for 10-20% of their maximum health.
	 * (1 minute cd)", and the same holds for it.
	 *
	 * TARGETING AND ATTITUDE STILL USE `AttitudeBetween`, madness included. This
	 * answers only "is that one of mine", never "may I strike it".
	 */
	static bool ShareSideIgnoringMadness(const AActor* A, const AActor* B);
};
