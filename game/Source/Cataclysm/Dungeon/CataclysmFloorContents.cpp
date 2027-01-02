// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmFloorContents.h"
#include "AbilitySystem/CataclysmCommand.h"
#include "AbilitySystem/CataclysmBladeEyes.h"
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmReaperSoul.h"
#include "AbilitySystem/CataclysmSkillModel.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "Dungeon/CataclysmGraveSoulShard.h"
#include "AbilitySystem/CataclysmBoneGiants.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "Character/CataclysmPlayerCharacter.h"

#include "AbilitySystem/CataclysmEnemyVisuals.h"
#include "AbilitySystem/CataclysmGroundLook.h"
#include "AbilitySystem/CataclysmGroundZone.h"
#include "AbilitySystem/CataclysmModelLook.h"
#include "AbilitySystem/CataclysmVoidDaggerLook.h"
#include "AbilitySystem/CataclysmPlantedWeapon.h"
#include "AbilitySystem/CataclysmProjectile.h"
#include "AbilitySystem/CataclysmTelegraphMarker.h"
#include "Dungeon/CataclysmSoulEmber.h"
#include "AbilitySystem/CataclysmTerrain.h"
#include "AbilitySystem/CataclysmTriggeredSkill.h"
#include "AbilitySystem/CataclysmUntilOver.h"
#include "AbilitySystem/CataclysmWarGreatswordLooks.h"
#include "AbilitySystem/CataclysmWarSpearLooks.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEventHorizon.h"
#include "Character/CataclysmNailerCharacter.h"
#include "Character/CataclysmWalkingGraveCharacter.h"
#include "Character/CataclysmOneOnOneArena.h"
#include "Dungeon/CataclysmFloorHazardSource.h"
#include "Dungeon/CataclysmHarvestedSoul.h"
#include "Dungeon/CataclysmFloorObstacle.h"
#include "Dungeon/CataclysmPlacedThingLook.h"
#include "Dungeon/CataclysmRuleModel.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Items/CataclysmDroppedItem.h"

namespace
{
	/**
	 * Destroy every actor of one class in a world. Returns how many.
	 *
	 * NAMED FOR THIS FILE. Unreal merges a module's `.cpp` files into one
	 * translation unit, so two files defining the same helper in an anonymous
	 * namespace collide -- and only once both are committed.
	 * `tools/tests/test_no_two_files_share_an_anonymous_helper.py` holds it.
	 */
	template <typename TActor>
	int32 FloorContentsDestroyEvery(UWorld& World)
	{
		TArray<TActor*> Doomed;
		for (TActorIterator<TActor> It(&World); It; ++It)
		{
			if (IsValid(*It))
			{
				Doomed.Add(*It);
			}
		}

		// GATHERED FIRST, THEN DESTROYED. Destroying from inside TActorIterator
		// modifies the level's actor array while it is being walked.
		int32 Destroyed = 0;
		for (TActor* Actor : Doomed)
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
				++Destroyed;
			}
		}
		return Destroyed;
	}
}

int32 UCataclysmFloorContents::ClearTheFloor(UWorld& World, bool bCarryFollowers, bool bKeepTheRulesCreatures)
{
	int32 Destroyed = 0;

	// FIRST, WHILE THE ENEMIES STILL STAND: whoever is inside one, hangs over a point or is under the floor comes out where they are.
	UCataclysmMovementSkill::EndEveryStay(World);

	if (bCarryFollowers)
	{
		// A PLAYER'S THRALLS AND FOLLOWING GADGETS STAY, AND EVERY OTHER PLACED
		// MACHINE GOES. Issue #1202, ruled 2026-09-30, and the owner's ruling of
		// 2026-12-04 on following gadgets; the header says why each. Gathered
		// first, destroyed after, for the reason `FloorContentsDestroyEvery` gives.
		TArray<AActor*> Doomed;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			if (IsValid(*It)
				&& !Cast<ACataclysmPlayerCharacter>(UCataclysmCommand::CommanderOf(*It)))
			{
				Doomed.Add(*It);
			}
		}
		for (TActorIterator<ACataclysmMinion> It(&World); It; ++It)
		{
			if (IsValid(*It) && It->IsDeployable() && !It->FollowsItsSummoner())
			{
				Doomed.Add(*It);
			}
		}
		for (AActor* Actor : Doomed)
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
				++Destroyed;
			}
		}
	}
	else if (bKeepTheRulesCreatures)
	{
		// EVERY CREATURE NOT RAISED BY A RULE, gathered first and destroyed after for the reason
		// `FloorContentsDestroyEvery` gives. Issue #753, the dungeon step.
		TArray<AActor*> Doomed;
		for (TActorIterator<ACataclysmEnemyCharacter> It(&World); It; ++It)
		{
			if (IsValid(*It) && !It->bRaisedByARule)
			{
				Doomed.Add(*It);
			}
		}
		// AND EACH GROUND ZONE ONE OF THOSE CREATURES LEFT, and no other: the rebuilt floor's rules drew the rest, and a
		// rule may draw its zones only while its list of them is empty (Wings of the Host's marks do), so a destroyed one
		// would not come back.
		// Gathered before any creature goes, while its zones still name it as their owner. Issue #753, Group 3a.
		TSet<AActor*> Creatures;
		Creatures.Append(Doomed);
		for (TActorIterator<ACataclysmGroundZone> It(&World); It; ++It)
		{
			if (IsValid(*It) && Creatures.Contains(It->GetOwner()))
			{
				Doomed.Add(*It);
			}
		}
		for (AActor* Actor : Doomed)
		{
			if (IsValid(Actor))
			{
				Actor->Destroy();
				++Destroyed;
			}
		}
	}
	else
	{
		Destroyed += FloorContentsDestroyEvery<ACataclysmEnemyCharacter>(World);
	}
	Destroyed += FloorContentsDestroyEvery<ACataclysmDroppedItem>(World);
	// AND THE HOLE THAT WAS DRAWING THEM IN, the enemy modifier Event Horizon's, in every branch: it is not saved, and it
	// stands where nothing died on the new floor. 2026-12-22.
	Destroyed += FloorContentsDestroyEvery<ACataclysmEventHorizon>(World);
	// AND A WALKING GRAVE'S COFFIN, which would open on the new floor, and a Nailer's nails: both outlive who made them.
	Destroyed += FloorContentsDestroyEvery<ACataclysmGravesCoffin>(World);
	Destroyed += FloorContentsDestroyEvery<ACataclysmNailersNail>(World);
	// AND WHAT LIES THERE OF THINGS BROKEN OR USED UP, which stays until the floor is left. A load lays it down again from
	// what was saved.
	Destroyed += FloorContentsDestroyEvery<ACataclysmPlacedWreck>(World);
	// AND EVERY SOUL, WHICH LASTS THE FLOOR AND NO LONGER: Reaper's Embrace's six-piece, ruled 2026-10-17 (#8) and
	// 2026-10-18 (R7). Beside the drops, the other thing lying on a floor to be picked up, and in both branches: a Soul
	// follows nobody down the stairs.
	Destroyed += FloorContentsDestroyEvery<ACataclysmReaperSoul>(World);
	// AND EVERY REMAINS, AND THE NECROMANCER'S TWO GIANTS, WHICH LAST THE FLOOR AND NO LONGER: the Death finish's slice D
	// (2026-11-26). Remains lie on the floor as a Soul does; the Abomination "fights for you until you leave the floor"
	// and the Bone Colossus is fed "over a floor", so neither follows the player down the stairs as a follower does.
	// In both branches, and the floor's tally of what it started with is forgotten with them.
	Destroyed += FloorContentsDestroyEvery<ACataclysmRemainsMarker>(World);
	Destroyed += UCataclysmBoneGiants::EndTheFloor(World);
	// AND EVERY SOUL SOUL HARVEST RELEASED THAT IS STILL FLOATING, giving nothing, in both branches: its demon was the
	// floor's, and a save already counted it as arrived (`ACataclysmDungeonGameMode::SoulHarvestHeldBy`), so a load that
	// rebuilds the floor gives it back through the creature's record. Ruled 2026-11-17, issue #1671.
	Destroyed += FloorContentsDestroyEvery<ACataclysmHarvestedSoul>(World);

	// EVERY SOUL SHARD OF THE DEATH BOSS'S, lying or flying. Not saved and not counted: a load gives the boss no Soul for
	// one, where a Harvested Soul above is counted as arrived, because the player can still take a shard back. Ruled
	// 2026-12-10, slice 3b's J6.
	Destroyed += FloorContentsDestroyEvery<ACataclysmGraveSoulShard>(World);

	// AND EVERY WEAPON LYING TO BE FETCHED, which goes back to its owner's hands: Cleaving Blow's thrown axe, WAR-AXE-H-7,
	// accepted 2026-12-13. In both branches: a weapon left on a floor the player has left, or on one a load has rebuilt,
	// could never be walked over, and its owner would fight unarmed for ever.
	Destroyed += ACataclysmPlantedWeapon::ReturnEveryWeaponWaitingToBeFetched(World);

	// AND THE THREE THINGS SECTION 6 OF THE SAVE DESIGN SAYS ARE NOT RESTORED. A
	// projectile still flying across a floor that has just been rebuilt, a
	// burning patch of ground under a creature that was never there, or a marker
	// telegraphing a wind-up that is not happening are each worse than a floor
	// that simply starts still. "Every creature resumes from a still moment."
	//
	// THE SAME THREE ARE WRONG ON A NEW FLOOR, for the same reason and without
	// needing a second argument: the player has walked down a flight of stairs
	// and the last floor's fight is over.
	Destroyed += FloorContentsDestroyEvery<ACataclysmProjectile>(World);
	// AND WHAT THE CREATURES' ATTACKS WERE SHOWING, the tail of a shot that has just gone included. No actors, so not counted.
	FCataclysmEnemyVisuals::EndAllIn(&World);
	// AND WHAT A TRAP OR A GADGET CAST THAT IS STILL STRIKING, at a place of the floor that is gone (2026-12-23). No actor,
	// so it is not among those counted.
	UCataclysmTriggeredSkill::EndDevicesStrikes(World);
	// AND WHAT A USE LEFT AT WORK AT A PLACE: a standing cut, a tear, a spear that flies on, an eye (2026-12-23).
	FCataclysmUntilOver::EndAll(World);
	// AND THE GREATSWORD'S BANNER, SLABS AND SWORD ON ITS CHAIN: the banner stood on the next floor for the rest of its ten seconds. BEFORE THE
	// BROKEN GROUND: a sword stopped in the air tears the last piece of its rut as it goes. Its hand holds it again.
	Destroyed += FloorContentsDestroyEvery<ACataclysmGreatswordPiece>(World);
	Destroyed += FloorContentsDestroyEvery<ACataclysmSwordOnAChain>(World);
	// AND WHAT THE BROKEN GROUND IS DRAWN AS, in every branch and before the zones and the terrain below: theirs would otherwise close by
	// itself, with dust and for three seconds more, on a new floor built at the same coordinates. 2026-12-23.
	Destroyed += FloorContentsDestroyEvery<ACataclysmGroundLook>(World);
	// AND THE SPEARS THAT STAND ON IT, for the same reason.
	Destroyed += FloorContentsDestroyEvery<ACataclysmSkillModel>(World);
	// NOT ON A SAVE'S RESTORE INSIDE A DUNGEON, which runs after the floor was rebuilt: what is lying there is the
	// rebuilt floor's, and the zones its creatures left were taken above with them. Issue #753, Group 3a.
	if (!bKeepTheRulesCreatures || bCarryFollowers)
	{
		Destroyed += FloorContentsDestroyEvery<ACataclysmGroundZone>(World);
	}

	// AND THE TERRAIN A SKILL RAISED, WHICH WAS MISSED WHEN THE LINE ABOVE WAS
	// WRITTEN. Issue #1647. `ACataclysmTerrain` was in neither list -- not
	// swept, and not named in the header's list of what is deliberately kept --
	// which is what made it an omission rather than a decision.
	//
	// A WALL IS THE WORST OF THE FOUR KINDS TO LEAVE BEHIND. The other three are
	// swept zones that pin or floor whoever stands in them, and a wall is solid
	// geometry built with `SetCanEverAffectNavigation(true)`. One surviving a
	// floor change is an obstacle in the new floor's pathfinding that nothing in
	// that floor's generation knows about.
	//
	// BESIDE THE BURNING GROUND RATHER THAN AT THE END, because the two are the
	// pair a skill leaves on the floor and a reader comparing them should find
	// them together. Comparing them is what found this gap.
	Destroyed += FloorContentsDestroyEvery<ACataclysmTerrain>(World);

	// AND THE RING WAR'S 1 ON 1 RAISED, WHICH WAS MISSED IN THE SAME WAY. Reported by the owner on 2026-12-16: a ring
	// standing when the player went down the stairs stood on every later floor, and the player's status line kept saying
	// "1 On 1". `ACataclysmOneOnOneArena` was in neither list, as the terrain was before issue #1647.
	//
	// A CARRIER THAT DIES OR IS DESTROYED TAKES ITS RING WITH IT (`ACataclysmEnemyCharacter::EndPlay`), and one taken as
	// a thrall ends its 1 On 1 at the take (`UCataclysmCommand::Subjugate`). THIS SWEEP IS FOR A RING WHOSE CARRIER IS
	// KEPT: a rule's creature on a save's restore inside a dungeon. The carrier stays and its ring goes, and it never
	// calls 1 On 1 again, because the row is once a carrier's life. A judgement by the coordinating session, 2026-12-16.
	//
	// IN EVERY BRANCH, as the terrain is: a ring is never saved, and the floor it stood on is gone or rebuilt.
	Destroyed += FloorContentsDestroyEvery<ACataclysmOneOnOneArena>(World);

	Destroyed += FloorContentsDestroyEvery<ACataclysmTelegraphMarker>(World);

	// AND THE DEATH BOSS'S SOUL EMBERS, which fly beside its grave markers and are drawn with no art.
	Destroyed += FloorContentsDestroyEvery<ACataclysmSoulEmber>(World);

	// AND WHOSE NAME THE FLOOR'S HAZARDS WERE DEALT IN, LAST OF ALL. A floor
	// hazard is owned by an ACataclysmFloorHazardSource rather than by a
	// creature or by the game mode, because every route that applies anything
	// in UCataclysmSkillEffects refuses unless the source resolves to an
	// ability system component. That actor's whole life is one floor, so it
	// goes when the floor does and the next floor makes its own.
	//
	// AFTER THE HAZARDS RATHER THAN BEFORE, so the order reads the way the
	// ownership does. Nothing depends on it -- both are destroyed in the same
	// call and a zone whose owner has gone simply sweeps nothing.
	//
	// THE HAZARD SOURCE, THE PILLARS AND THE PITS ARE KEPT ON A SAVE'S RESTORE INSIDE A DUNGEON, which runs after the
	// floor was rebuilt: the gates', the section barriers' and the statues' pillars are the rebuilt floor's own, and
	// destroying them opened every gate and barrier and left every statue's cell walkable after a load. Issue #753,
	// Group 3a. The hazard source would be made again on demand; it is kept because it is the rebuilt floor's too.
	if (!bKeepTheRulesCreatures || bCarryFollowers)
	{
		Destroyed += FloorContentsDestroyEvery<ACataclysmFloorHazardSource>(World);
		// AND WHAT IS SEEN OF THE RULES THAT COUNT, the Blood Altar and what lies on the stairs: on a save's restore they are
		// the rebuilt floor's.
		Destroyed += FloorContentsDestroyEvery<ACataclysmRuleModel>(World);
		// AND A RULE'S PILLARS AND PITS, which close cells of the floor they stood on. Issues #1820 and #41. At a floor
		// change the game mode removes them first, giving their cells back.
		Destroyed += FloorContentsDestroyEvery<ACataclysmFloorObstacle>(World);
	}

	// AND THE LOOKS MADE OF MODELS, in every branch, but for one on a body that goes along: the player's own aura must not vanish on the
	// stairs. THE VERY LAST, because a look may hang on a creature, a zone or anything else above, and goes when that is gone; asked before,
	// it would close by itself for half a second on the new floor. 2026-12-23.
	Destroyed += ACataclysmModelLook::EndWithTheFloor(World);
	// AND WHAT THE VOID'S DAGGER SHOWS, which holds such looks and a coat on a body.
	Destroyed += FCataclysmVoidDaggerLook::EndWithTheFloor(World);
	// AND WAR'S PLANK SHIELDS AND IRON TIPS round a machine or a trap that is gone, for the same reason: they folded down and rose on the new floor.
	Destroyed += ACataclysmSpearPiece::EndWithTheFloor(World);
	// AND THE EYES ON A BLADE, which belong to no model of their own.
	Destroyed += ACataclysmBladeEyes::EndWithTheFloor(World);

	return Destroyed;
}
