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
