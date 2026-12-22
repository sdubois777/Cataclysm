#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"

/**
 * Which enemies one group of a use's instances has struck, so each enemy is struck by at most one instance of the
 * group. The shotgun stat, ruled by the coordinating session under the owner's words on 2026-12-05.
 *
 * THE OWNER'S RULE: "Generally the idea is, anything that sends multiple projectiles/explosions/fissures/etc can only
 * hit the same target once. But that's boring and I think we should have the work around". THE WORK AROUND is the flag
 * `can_shotgun` (`UCataclysmSkillTemplate::CanShotgunStat`): a skill holding it, asked with its own tags, makes no
 * record, and every instance strikes as it did before.
 *
 * A GROUP IS INSTANCES OF ONE KIND THAT ONE USE MAKES AT THE SAME MOMENT: the two explosions of a movement skill's ends,
 * the traps of a ring set off together, the minions and remains one landing detonates, the wisps of one collapse, and the
 * detonations along the projectiles of one fanned use or one throw. Instances that come one after another (a rack's
 * throws, a spin's swings, an aura's pulses, ground on its frequency) are not a group and make no record. A
 * projectile's own landing keeps its own record, `ACataclysmProjectile::JoinsAUse`, older than this one.
 *
 * AN ENEMY IS NOTED ONLY WHEN A BLOW LANDED ON IT, as a projectile's record is written only for a hit that dealt
 * damage: an instance that dealt it nothing leaves it for the next instance of the group.
 *
 * NULL MEANS NO LIMIT. Both helpers take a pointer, so a site with no group open, or a skill that can shotgun, passes
 * null and strikes every enemy every time, as every site did before.
 */
struct FCataclysmStruckOnce
{
	/** Whether `Target` may still be struck by this group: always, when `Record` is null. */
	static bool MayStrike(const FCataclysmStruckOnce* Record, const AActor* Target)
	{
		return !Record || !Target || !Record->Struck.Contains(TWeakObjectPtr<const AActor>(Target));
	}

	/** Note that a blow of this group landed on `Target`. Nothing, when `Record` is null. */
	static void NoteStruck(FCataclysmStruckOnce* Record, const AActor* Target)
	{
		if (Record && Target)
		{
			Record->Struck.Add(TWeakObjectPtr<const AActor>(Target));
		}
	}

	/** How many enemies the group has struck. Read by tests. */
	int32 Num() const
	{
		return Struck.Num();
	}

private:
	TSet<TWeakObjectPtr<const AActor>> Struck;
};

struct FCataclysmOneCastsSweeps;

/**
 * Which cast of one gadget's volley struck each enemy first, so an enemy takes damage from only one of them. Ruled by the
 * coordinating session on 2026-12-21 for a gadget that casts one of its player's skills when a volley comes round
 * (`ACataclysmMinion::FireVolley`): without it an area skill cast at ten enemies standing together strikes each of them
 * ten times.
 *
 * AN ENEMY BELONGS TO THE FIRST CAST WHOSE BLOW LANDED ON IT, by that cast's number, which is its use's
 * (`UCataclysmAbilitySystemComponent::BeginAUse`). So one cast that strikes an enemy twice, a spin or a glancing shot,
 * still does. A TRAP A CAST PLACED STRIKES UNDER THE NUMBER OF THAT CAST however often it goes off, so two wires of one
 * volley never cut the same enemy and one that arms again still may.
 *
 * NOT LIFTED BY `can_shotgun`, whose rows speak of "everything one use sends out at once": a volley is several uses.
 *
 * THE GROUND THE CASTS LEAVE HAS A RECORD OF ITS OWN, `Sweeps`, shared by the patches of all of them: an enemy standing in
 * several is damaged once a second between them, as between the patches of one Earthquake.
 */
struct FCataclysmVolley
{
	/** Whether cast `CastNumber` of this volley may strike `Target`: until another cast of it has. */
	bool MayStrike(const AActor* Target, int32 CastNumber) const
	{
		const int32* First = StruckBy.Find(TWeakObjectPtr<const AActor>(Target));
		return !First || *First == CastNumber;
	}

	/** Note that a blow of cast `CastNumber` landed on `Target`. The first cast noted for an enemy stays the one. */
	void NoteStruck(const AActor* Target, int32 CastNumber)
	{
		if (Target && !HasStruck(Target))
		{
			StruckBy.Add(TWeakObjectPtr<const AActor>(Target), CastNumber);
		}
	}

	/** Whether any cast of this volley has struck `Target`. */
	bool HasStruck(const AActor* Target) const
	{
		return StruckBy.Contains(TWeakObjectPtr<const AActor>(Target));
	}

	/** How many enemies the volley has struck. Read by tests. */
	int32 Num() const
	{
		return StruckBy.Num();
	}

	/** Whom the patches of ground its casts left have damaged, and when. */
	TSharedPtr<FCataclysmOneCastsSweeps> Sweeps;

private:
	TMap<TWeakObjectPtr<const AActor>, int32> StruckBy;
};

/** One record for each attack a gadget fires in a volley: its own first, then each bolted onto it, in their order. */
using FCataclysmVolleyRecords = TArray<TSharedPtr<FCataclysmVolley>>;

/** One cast of a volley: whose volley, and the number the volley knows the cast by. No volley for every other use. */
struct FCataclysmCastOfAVolley
{
	TSharedPtr<FCataclysmVolley> Volley;
	int32 CastNumber = 0;
};
