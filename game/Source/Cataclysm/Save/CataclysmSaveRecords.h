// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmClassStats.h"
#include "Character/CataclysmLethality.h"
#include "Character/CataclysmPassiveTree.h"
#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireMap.h"
// For `FCataclysmDaysAway`, the run record's summary of the last walk's days since version 6. Issue #2733 slice 3.
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmMerchant.h"
#include "Items/CataclysmInventoryComponent.h"
#include "Save/CataclysmSavePartition.h"
#include "Save/CataclysmSaveRecord.h"
#include "Templates/SubclassOf.h"
#include "CataclysmSaveRecords.generated.h"

/**
 * WHAT THESE THREE CLASSES ARE, AND WHAT THEY ARE NOT YET.
 *
 * They are the SHAPE of the three records `docs/Save_System_Design.md` section 2
 * describes, so that the storage layer and the fixture tests have something real
 * to write and read.
 *
 * MOST OF THE FIELDS THE DESIGN LISTS HAD NO RUNTIME SOURCE when these classes
 * were written. Nothing in the game then produced a character level, an
 * attribute allocation, a passive tree allocation, the 19 equipped slots, a
 * stash, an empire graph or a dungeon timer. Those are issues #50, #38, #42 and
 * others, and each field below says whether it has a source now. The fields below that have no
 * source are still declared, because a field added later with a sensible default
 * is NOT a schema version bump -- section 5, "What a version bump means in
 * practice" -- so declaring them early costs nothing and leaves the file shape
 * settled. Each one says what fills it.
 *
 * WHAT IS DELIBERATELY ABSENT is listed on each class rather than left to be
 * noticed, because a reader comparing this against the design document should be
 * able to tell an omission from an oversight.
 */

/**
 * One burning patch a floor rule left, where it lies and the burn it was charged at: Quarantine Breach's (Issue #753,
 * Group 3c-1) and a Plague Harbinger's trail (3d-2). Here, before the creature record, which holds a Harbinger's trail.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedPatch
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Burn = 0.0f;
};

/**
 * One creature on the floor, as it stood when the game last wrote itself.
 *
 * THIS IS THE LEFT-HAND COLUMN OF THE TABLE IN SECTION 6 and nothing else. The
 * project owner set the rule on 2026-08-20: the game saves itself constantly so
 * that a Hardcore character cannot leave a losing boss fight by closing the
 * game, and a fight resumes as "a neutral restart with the damage kept". A boss
 * keeps every point taken off it.
 *
 * WHAT IS NOT HERE IS NOT AN OVERSIGHT. How far through a wind-up the creature
 * was, where it was in its attack cycle, what it had in flight, and how long its
 * buffs had left are all excluded on purpose. Section 6: that is the data whose
 * shape changes with every patch, and a persisted field whose shape changes takes a
 * version bump, which refuses every older save (2026-11-27), so persisting combat
 * choreography would refuse saves every patch for state nobody wants preserved. It can
 * be tightened later, one field at a time, each as its own version bump.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedCreature
{
	GENERATED_BODY()

	/** Which row of `game/Data/EnemyArchetypes.csv` this creature is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName ArchetypeRow;

	/** Its rung on the rarity ladder, as `ACataclysmEnemyCharacter::RarityStep`
	 *  holds it: 0 is Common and 4 and above is a boss. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RarityStep = 0;

	/** Rows of `game/Data/EnemyModifiers.csv`, as `ModifierRows` holds them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FName> ModifierRows;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector Location = FVector::ZeroVector;

	/** Which way it faces. Yaw alone, because a creature does not pitch or roll. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Yaw = 0.0f;

	/** The health it had. THE WHOLE POINT OF THE RECORD: a boss that was down to
	 *  a tenth comes back down to a tenth. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Health = 0.0f;

	/**
	 * The health it would have at full.
	 *
	 * KEPT AS WELL AS THE HEALTH LEFT, AND IT IS NOT REDUNDANT. A creature's
	 * maximum health is a property of the ENCOUNTER rather than of the species:
	 * the same Brute is tougher deeper in a dungeon, and `ACataclysmGameMode`
	 * already sets it per spawn. Without this, a restored creature would fall
	 * back to whatever its class defaults to -- and the vital attribute set
	 * clamps health to the maximum, so a boss with 137 health left and a
	 * default maximum of 100 would come back with 100. **That was a real
	 * failure and a test caught it**, which is why the field exists.
	 *
	 * ZERO MEANS THE CREATURE KEEPS WHATEVER ITS CLASS GIVES IT, which is what
	 * a record written before this field existed reads back as.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float MaxHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float EnergyShield = 0.0f;

	/** The energy shield it would have at full. Zero for the same reason.
	 *  Most creatures have none at all. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float MaxEnergyShield = 0.0f;

	/**
	 * Whether a floor rule had raised it from the dead, as
	 * `ACataclysmEnemyCharacter::bRisenFromTheDead` holds it, so that it still pays nothing when it
	 * dies again. The owner's decision of 2026-09-17: a revived creature pays nothing twice. Dead
	 * Rising, Divine Resurgence and Vengeful Wraiths raise such creatures.
	 *
	 * THE ONE RULE MARK THIS RECORD CARRIES. A risen creature is one of the floor's own enemies and
	 * comes back; a creature a rule MADE is not written at all (see
	 * `FCataclysmSaveGather::FloorFrom`), and every other rule mark -- a bond, a Harbinger's mark --
	 * is rule state, which is not saved.
	 *
	 * ADDED WITHOUT A VERSION BUMP, as `UCataclysmRunSave::PartialDay` was: a `SaveGame` field
	 * missing from a file keeps its default, and false is what every creature in an older file was.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bRisenFromTheDead = false;

	/**
	 * WHAT THIS CREATURE WAS TO THE WALK, carried by its own record so that the creature spawned from it can be
	 * linked back with no saved identifier. Issue #753, Group 2, ruled 2026-10-30. Each defaults to "nothing", which
	 * is what every creature in an older file was; not a version bump.
	 *
	 * A THRALL: commanded by the player (`UCataclysmCommand::Subjugate`), whether it is the Second Self, the Fervour
	 * it holds back (`ReservedFervour`) and the health multiplier its commander gave it. The load re-links it with
	 * these and does NOT call `Subjugate`, which would rescale it and heal it to full.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bCommandedByThePlayer = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSecondSelf = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ReservedFervour = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float CommanderHealthMultiplier = 1.0f;

	/**
	 * AND THE SKILL THAT TOOK IT, since issue #2840: `ACataclysmEnemyCharacter::TakenBySkillRow`, the row its blows credit
	 * and whose levelling lowers its Fervour reserve, and `TakenLevelFactorOnCreatures`, that skill's level factor at
	 * the take, which its blows on creatures are multiplied by. Both read once at the take by
	 * `UCataclysmSummonSkill::Possess`, and lost on a load until this. None and 1 for a creature no skill took.
	 *
	 * A RUN RECORD STEP, 16 TO 17, unlike the four above: the upgrade step to version 17 (removed 2026-11-27) wrote Subjugate's row and 1 on a thrall in
	 * an older file, not the defaults (the coordinating session's ruling of 2026-11-22, Q1).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName TakenBySkillRow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TakenLevelFactorOnCreatures = 1.0f;

	/**
	 * A FOLLOWER OF A THRALL: on the player's side and not commanded by the player itself, as the Imps a taken Gatekeeper
	 * calls are. They stay on that side after the Gatekeeper dies. `CommandersRecord` is the place in this list of
	 * the creature it follows, and -1 when that one is dead. Until 2026-12-21 the record said neither, so a load
	 * put such a creature back as the player's enemy, on the list that holds the stairs shut.
	 *
	 * NOT A VERSION BUMP: a file written before this reads false and -1, and its creature comes back as it did then.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bFollowsAThrall = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 CommandersRecord = INDEX_NONE;

	/**
	 * SOUL HARVEST: the souls this creature holds, and the maximum health they added, which `MaxHealth` above already
	 * includes. Its attack damage and resistance additions are worked out again from the souls on a load.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 SoulHarvestSouls = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SoulHarvestHealthAdded = 0.0f;

	/** NOTHING IS FORGOTTEN: the boss the void fed. Its maximum health above already holds what the void gave. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bFedByNothingIsForgotten = false;

	/**
	 * The creature's own attack damage, what `ACataclysmEnemyCharacter::SetAttackDamage` was given: before its
	 * rarity's scale, which `RarityStep` brings back, the floor rules' multipliers, which their beats re-apply, and
	 * any rule's addition, which the roles above bring back. Issue #753, Group 2, ruled 2026-10-30.
	 *
	 * A FAULT SINCE #751, NOT A NEW FIGURE: nothing saved it and `FCataclysmSaveApply::CreatureInto` never set it, so
	 * every creature a load put back had its class's starting damage, which read 0. ZERO MEANS NOT SAVED, which is
	 * what an older file reads as, and the restore then leaves the damage as before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float AttackDamage = 0.0f;

	/**
	 * THE REST OF WHAT PLACEMENT SETS, found by the sweep of 2026-10-30 (#753, Group 2), each a fault since #751 like
	 * the damage: the starting maximum health (`SetHealth`), which a later `ApplyStartingAttributes` rebuilds the
	 * maximum from; the armour (`SetArmour`); and the placed damage multiplier (`SetPlacedDamageMultiplier`), which
	 * Grave Tide sets once on the creatures its wave raises. Zero health, armour below zero and a multiplier of 1 mean
	 * not saved, which is what an older file reads as, and leave the creature as before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float StartingHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Armour = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float PlacedDamageMultiplier = 1.0f;

	/**
	 * HOW FAR THE CREATURE SEES, AS A MULTIPLE OF ITS CLASS'S RADIUS (`ACataclysmCharacterBase::SightRadiusMultiplier`),
	 * and THE ONE ROW OF ITS MODIFIERS THE FLOOR GAVE (`ACataclysmEnemyCharacter::FloorRealityRow`, Unstable
	 * Dimensions'). Placement sets both and nothing sets either again on a restored creature: a Horde creature saw at
	 * its class's radius after a load instead of thirty times it, and a creature raised a rung later counted the floor's
	 * row as its own and drew one modifier too few. One and none mean not saved, which is what an older file reads as,
	 * and are each field's own default. Issue #753, Group 3a.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SightRadiusMultiplier = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName FloorRealityRow = NAME_None;

	/**
	 * THE SOUL CHAINS GATE THIS CREATURE BEARS THE CHAIN OF, by the gate's index, or -1 for none: a closed gate's
	 * bearer. A load destroys the floor's fresh creatures, the rebuilt floor's bearers among them, and without this a
	 * closed gate counted its bearers dead on the next beat and opened and paid its drops. Put back by
	 * `ACataclysmDungeonGameMode::RestoreCreatureRoles`. Issue #753, Group 3c-1, ruled 2026-10-30.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 SoulChainsGate = -1;

	/**
	 * THE ROLES THE FLOOR'S RULES GAVE THIS CREATURE, put back by `ACataclysmDungeonGameMode::RestoreCreatureRoles`.
	 * Issue #753, Group 3d-1, ruled 2026-10-30. Without them a load gave the rebuilt floor's fresh creatures each role,
	 * destroyed them, and the rule read its role-holder dead on the next beat:
	 * - the section Lightforged Walls placed it in, or -1: every barrier opened on the first beat, sections full or not;
	 * - the Plaguebearer: its stacks cleared on the first beat, as at its death, and it came back hostile;
	 * - one of Quarantine Breach's released creatures: its death spread no patch;
	 * - the drops it ate under Famished Beasts and the health that rule added: its damage bonus was lost, and a drop
	 *   eaten after the load put a share on top of the share already in the saved maximum.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 FloorSection = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsPlaguebearer = false;

	/**
	 * Infernal Seals: which quarter of the seal it carries, 1 to 4, or 0 for none. Without it a load opened the stairs: see
	 * `FCataclysmSavedFloorRuleState::InfernalSealBearers`. No version change. 2026-12-24.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 InfernalSealQuarter = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bQuarantineReleased = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 FamishedDropsEaten = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float FamishedHealthAdded = 0.0f;

	/**
	 * AND THE REST OF THE ROLES, since Group 3d-2, ruled 2026-10-31:
	 * - Morale Break: the group it was placed in and that group's middle cell (-1 for none), and whether it leads the
	 *   group or is panicking. Without them every leader read dead on the first beat and nobody panicked;
	 * - a Plague Harbinger, and its trail: the patches it laid, at the burn charged (QA), where it laid the last, and
	 *   whether it has laid one. Without them no trail was laid and its death neither cleansed nor weakened;
	 * - Grim Totems' cleanse: its damage multiplier, 1.0 for none, which lasts as long as it lives.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PackGroup = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FIntPoint PackMiddleCell = FIntPoint(-1, -1);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsMoraleLeader = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsPanicked = false;

	/** Whether it is one of those who stood on an army's floor of War's siege at the start. False in an older file. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bOfTheSiegesArmy = false;

	/** Whether it came in a wave of a Hollow's seal, which counts how many of those are alive. False in an older file. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bFromAHollowsWave = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bPlagueHarbinger = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedPatch> HarbingerPatches;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector HarbingerLastPatchAt = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bHarbingerHasLaidAPatch = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float GrimTotemsDamageMultiplier = 1.0f;

	/**
	 * THE RULE THAT RAISED THIS CREATURE IN PLAY, by a plain tag, and its group in that rule (for Pandora's spawn, the
	 * place of its box's waves in the floor record), or none and -1 for a creature no rule raised. Since Group 3d-3a,
	 * ruled 2026-10-31 (Q5 of 3d): a creature a rule raised and that stands at the save is saved as a record, its health
	 * and place kept, and put back into its rule's list; one with no tag is still not saved. See
	 * `ACataclysmDungeonGameMode::RaisedByOf`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName RaisedBy = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RaisedGroup = -1;

	/** A Carrion Feast feeder's own maximum health, before the carcasses eaten strengthened it. Issue #753, 3d-3b. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float CarrionFeederOwnMaxHealth = 0.0f;

	/**
	 * WHETHER IT IS A VENGEFUL WRAITH, written by `ACataclysmDungeonGameMode::CreatureRolesInto` for a creature in the
	 * rule's list that carries `ACataclysmEnemyCharacter::bIsVengefulWraith`, and put back by `RestoreCreatureRoles`,
	 * which puts it in the list again and writes the row's figures again: a tenth of every hit, its 20% increased
	 * damage as its own part, its two speeds and its sight. Issue #2725. Until then a wraith came back from a load as
	 * an ordinary risen creature of its kind: it paid nothing and saw as far, and took every hit in full, hit 20% less
	 * hard and moved at its kind's speed.
	 *
	 * RUN RECORD VERSION 10, the run record's own number and not the character record's: a field added to a record
	 * takes a version (the fixtures README, 2026-11-02), and the creature is inside the run record. The upgrade step to version 10 (removed 2026-11-27)
	 * writes false on every saved creature of a run written at 9, because nothing in an older file tells a wraith from
	 * another creature a rule raised; such a wraith comes back as one did before this field.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsVengefulWraith = false;

	/**
	 * WHETHER IT IS A DEMON PRINCE, `ACataclysmEnemyCharacter::bIsADemonPrince`, written by
	 * `ACataclysmDungeonGameMode::CreatureRolesInto` and put back by `RestoreCreatureRoles`. Issue #3071. Until then a
	 * prince came back from a load as an ordinary creature of its kind at the prince's rung: no "Demon Prince" under its
	 * bar, and its death could bring another prince, which the rule forbids (ruled 2026-12-02, issue #3027).
	 *
	 * A FIELD OF ITS OWN AND NOT A `RaisedBy` TAG, as the wraith's is: a prince is one of the floor's creatures, which
	 * the stairs' seal and the floor's clear count, and a `RaisedBy` tag would put it back as raised by a rule
	 * (`bRaisedByARule`), which they do not count. RUN RECORD VERSION 23.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsADemonPrince = false;

	/**
	 * WHETHER IT IS A VAMPIRE LORD, `ACataclysmEnemyCharacter::bIsAVampireLord`, written and put back as
	 * `bIsADemonPrince` is, for the same reason. Issue #3071. The mark puts "Vampire Lord" under the bar and does
	 * nothing else; the lord's rung and sight are the creature's own saved figures, and "its coffin's lord has come" is
	 * the coffin's, in the floor's rule state. RUN RECORD VERSION 23.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsAVampireLord = false;

	/** The empire tree's Marked Prey, and one that its Endless Ranks has stood up once (`ACataclysmEnemyCharacter::
	 *  bIsMarkedPrey`, `bRoseOneRankHigher`), 2027-01-01. FALSE IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP: a file
	 *  without them was written before there were any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsMarkedPrey = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bRoseOneRankHigher = false;

	/**
	 * WHETHER IT IS ONE OF THE HORDE WAVE STILL ARRIVING OR LAST ARRIVED (`ACataclysmDungeonGameMode::CurrentWave`),
	 * written by `CreatureRolesInto` and put back by `RestoreCreatureRoles`. Issue #3213: a load builds the floor again,
	 * which queues its wave again, and the wave's creatures that had arrived came back outside the wave as well as in
	 * it. With this and the wave's progress in the floor's rule state, they come back in the wave and only the rest of it
	 * walks in. FALSE IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP, as `bHordeArenaCleared`: a file without it
	 * loads as it did before this field.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bInCurrentWave = false;

	/**
	 * VOID TWIN, the Void's enemy modifier: whether this creature has split, whether it is the second half of one that
	 * did, and the maximum health added so that a half can hold what it was given (`FCataclysmVoidModifierState`). A
	 * creature splits once in its life, so a load must not give it a second time. NOT A VERSION BUMP: a file without them
	 * reads false, false and 0, which is what every creature was before any split. 2026-12-22.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bHasSplit = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsASplitHalf = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SplitHalfHealthAdded = 0.0f;

	/**
	 * THE LOWEST SHARE OF ITS HEALTH THE VOID AURA FEEDING DARK HAS NOTED, in percent
	 * (`ACataclysmEnemyCharacter::LowestHealthNotedForFeedingDark`). Without it a Boss that had healed before the save
	 * paid a second time after the load for health it had lost before. 100, none noted, IS THE HONEST DEFAULT and NOT A
	 * SCHEMA VERSION BUMP, as `bInCurrentWave` above: a file without it loads as one whose Bosses paid for nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float LowestHealthNotedForFeedingDark = 100.0f;

	/**
	 * WHICH OF ITS KIND'S BODIES IT WEARS (`ACataclysmEnemyCharacter::WhichBody`), so that the Imp a player fought is the same Imp
	 * after a load. -1, none chosen, IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP, as `bInCurrentWave` above: a creature of a
	 * file without it is given a body as a new one is. 2026-12-23.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WhichBody = -1;
};

/**
 * One drop lying on the floor that nobody picked up. Section 6 keeps these.
 *
 * A DROP IS EITHER GEAR OR A STACK OF CRAFTING MATERIALS, never both, and
 * `ACataclysmDroppedItem` is one actor class for the two because everything
 * about lying on a floor is the same for them: a position, a name, a colour and
 * a click. This mirrors that, and the pair of material fields is the pair
 * `FCataclysmCarriedSlot` already uses for the same distinction.
 *
 * WHAT IS NOT HERE: the drop's printed name, the colour it is drawn in, its
 * rarity and the material's tier. All four are worked out from the two fields
 * above plus the game's data tables, so persisting them would store a second
 * copy of something derived -- and a copy written by an older build would be
 * the OLD name after an item was renamed in the design workbook.
 * `ACataclysmDroppedItem::DescribeItself` is what fills them in again.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedGroundItem
{
	GENERATED_BODY()

	/** The gear item. Its Base is None when the drop is crafting materials. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FCataclysmItem Item;

	/** Which crafting material this is, as a row key in
	 *  `game/Data/CraftingMaterials.csv`. None when the drop is gear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Material;

	/** How many of that material lie here. Zero when the drop is gear. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 MaterialQuantity = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector Location = FVector::ZeroVector;

	/**
	 * A creature a dungeon rule raised mid-floor dropped this, so Trick or Treat rolls nothing for it. Without it a load
	 * gave such a drop a roll it never had. Issue #753, Group 3d-4a, ruled 2026-10-31 (Q3 b).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bDroppedByARaisedCreature = false;

	/**
	 * How much gold this pile holds, or zero when the drop is gear or a crafting material. Issue #2742, run record
	 * version 7. Without it a save made mid-floor lost every pile not yet collected.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Gold = 0;

	/**
	 * Which gem lies here, its rarity and how many, or None and zero when the drop is not gems. Issue #46, slice G5.
	 * Without them a save made mid-floor lost every gem not yet collected.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Gem;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	ECataclysmRarity GemRarity = ECataclysmRarity::Everyday;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 GemQuantity = 0;

	/** Whether this drop is crafting materials rather than a piece of gear. */
	bool IsMaterial() const { return !Material.IsNone() && MaterialQuantity > 0; }
};

/**
 * Where one character was standing and what it had left.
 *
 * KEYED BY THE CHARACTER'S IDENTIFIER because the run record is shared by the
 * party. In solo play there is one of these; in co-operative play there are up
 * to four, and each names which character record it belongs to.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedCharacterPlacement
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FGuid CharacterId;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Yaw = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Health = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Mana = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float EnergyShield = 0.0f;

	/**
	 * The charges in each potion slot, `UCataclysmPotions::SlotCount` of them. Issue #753, the dungeon step, ruled
	 * 2026-10-30: a load that handed back full potions mid-dungeon would be the most direct reset a player could use.
	 *
	 * AN EMPTY LIST MEANS NOT SAVED, which is what a file written before the field reads as, and
	 * `FCataclysmSaveApply::PlacementInto` then leaves the slots as they are. NOT A SCHEMA VERSION BUMP, for the run
	 * record's `PartialDay` reason.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> PotionCharges;

	/** The drinks taken this walk, which `Famine_Diminishing_Returns` weakens each drink by. Saved with the charges. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PotionsDrunk = 0;

	/**
	 * The player's class resource (Fervour), as it stood. Issue #753, Group 2, ruled 2026-10-30. Written back after
	 * the thralls are re-linked, so the clamp every write meets (`UCataclysmClassResourceAttributeSet::PreAttributeChange`,
	 * to the maximum less the Fervour the thralls hold back) meets the same reserve it met when saved.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ClassResource = 0.0f;
};

/** One death Echoes of the Past will bring back: the creature's kind by name, its rung, its attack. Issue #753. */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedEcho
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Kind;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Rung = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Attack = -2;
};

/**
 * What the rules of the dungeon being walked have built up across its floors. Issue #753, Group 1, ruled 2026-10-30.
 *
 * WHY. `docs/Cataclysm_GDD_v2.md`: quitting buys "a breather and not a reset", so a cost or a reward a dungeon's rules
 * have added up over the floors walked must come back with the run. Each field is the game mode's own counter of the
 * same name, read by `ACataclysmDungeonGameMode::WalkStateNow` and written back by `RestoreWalkState`.
 *
 * WHAT IS NOT HERE, ON PURPOSE. The timers (section 6 of `docs/Save_System_Design.md`: remaining durations are not
 * restored); a Wild Magic or Echo Chamber draw not yet fired (the ability being cast is not restored); the "applied"
 * mirrors, which the rules' steps rebuild; `MetresWalkedAtLastCleanse`, which is compared with a figure no record holds;
 * and every rule's state that lasts one floor or belongs to a creature, which #753's later groups save.
 *
 * ALL ZERO, WITH NO PACT BUFF, WHILE NO DUNGEON IS BEING WALKED, and that is what a file written before the struct
 * reads as. NOT A SCHEMA VERSION BUMP, for the `PartialDay` reason.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedWalk
{
	GENERATED_BODY()

	/** March of Progress: commanders killed this walk. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 MarchOfProgressCommandersKilled = 0;

	/** Pact of Temptation: the buff held now and the one offered next, or -1; the curses taken of each kind; pacts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PactBuffNow = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PactBuffNext = INDEX_NONE;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> PactCurseCounts;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PactsTaken = 0;

	/** The floors of this dungeon left in time for the empire tree's Double Time, 2027-01-01. NOUGHT IS THE HONEST DEFAULT
	 *  and NOT A SCHEMA VERSION BUMP: a file without it was written before the node did this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 QuickFloors = 0;

	/** Blood Debt: what has been paid. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 BloodDebtPaid = 0;

	/**
	 * Funereal Procession (issue #3025): how many bearers are left in this dungeon, and where the procession is on this
	 * floor: each one's share of its health, the coffin's, and how far they have walked, in centimetres. A record
	 * written before there were any holds no shares, and the floor's procession begins as a new one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 ProcessionBearersLeft = 6;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> ProcessionBearersHealth;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ProcessionCoffinHealth = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ProcessionWalkedCm = 0.0f;

	/** Whether this floor's procession is over: it reached the way out, or its coffin was broken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bProcessionOverHere = false;

	/**
	 * Supply Lines: the wagon's share of its health, nought once it is destroyed, how far along this floor's way it is, and
	 * whether it has been brought to the end of the dungeon. A record written before there was one holds a whole wagon at
	 * the beginning of its way.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SupplyWagonHealth = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SupplyWagonRolledCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSupplyWagonDelivered = false;

	/** Blood Price: the stacks bought. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 BloodPriceStacks = 0;

	/** Infernal Beacons: the stacks the creatures carry. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 InfernalBeaconStacks = 0;

	/**
	 * Phylactery: the percent off the player's three maxima since its revival in this dungeon, nought before it. Above
	 * nought also means the revival is spent for this dungeon. The Soul Collector tree's slice 8a (2026-12-20).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float PhylacteryMaximumsLessPercent = 0.0f;

	/** Abyssal Rifts: rifts closed, which since issue #2864 is rifts destroyed. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 AbyssalRiftSuccesses = 0;

	/** Raw Sewage: the stacks on the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RawSewageStacks = 0;

	/** Pestilent Empowerment: beacons left standing on the floors left. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PestilentBeaconsLeftStanding = 0;

	/** Wasting Sickness: the stacks on the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WastingSicknessStacks = 0;

	/** Starvation Curse: the stacks of each kind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 StarvationCurseMovementStacks = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 StarvationCurseHealthStacks = 0;

	/** Chaos Touched: the stacks of each kind. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> ChaosTouchedStacks;

	/** Nothing Is Forgotten: what the void holds, and what it has given. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float NothingIsForgottenHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float NothingIsForgottenDamage = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float NothingIsForgottenHealthGiven = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float NothingIsForgottenDamageGiven = 0.0f;

	/** Trick or Treat: pickups taken and creatures raised. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 TrickOrTreatPickups = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 TrickOrTreatRaised = 0;

	/** Echo Chamber: copies made, and hits they landed on the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 EchoChamberCopiesMade = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 EchoChamberHitsOnThePlayer = 0;

	/** Wild Magic: how many times it triggered, and the last skill it drew. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WildMagicTriggered = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName WildMagicLast;

	/** Soul Harvest: souls given. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 SoulHarvestGiven = 0;

	/**
	 * Group 2, ruled 2026-10-30: the walk's state held for creatures, which needs no creature identity. The
	 * Corrupted Stalker's hunt (whether it has hunted, whether it was slain, the share of its health left, its
	 * potions); Echoes of the Past's two lists; and Nihil's Embrace's metres walked since the last cleanse, one figure
	 * rather than the player's whole walked total. The Stalker itself is raised by its rule again, after the floor's
	 * wait, which is a timer and restarts.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bCorruptedStalkerHasHunted = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bCorruptedStalkerSlain = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float CorruptedStalkerHealthShare = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> CorruptedStalkerPotionCharges;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedEcho> EchoesThisFloor;

	/** The last floor's dead still to come back: an echo that struck or vanished before the save is left out (#2740). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedEcho> EchoesFromLastFloor;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float MetresWalkedSinceCleanse = 0.0f;

	/**
	 * The corrupted double's hunt, the dungeon's half: whether it has hunted an earlier floor (so it follows thirty
	 * seconds in, at the entrance), the share of its health it carries, and its four potion slots' charges. Issue #2688.
	 * Without them a player could quit and load to raise a wounded double again at full health, a minute in, at the far
	 * end of the floor (ruled 2026-11-02). RUN RECORD VERSION 2: the upgrade step to version 2 (removed 2026-11-27) wrote these defaults.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bConsumptionDoubleHasHunted = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ConsumptionDoubleHealthShare = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> ConsumptionDoublePotionCharges;

	/**
	 * Whether the character in this record lies dead by its corrupted double's hand, which loses the run when it stands
	 * back up. Issue #2693. True only in a record written between the killing blow and the character standing up: a load of
	 * such a record runs the death again, and nothing else in it says who killed the character. NO VERSION RAISED: a file
	 * without it reads as false, an ordinary death, which is what every such death was before.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bKilledByTheConsumptionDouble = false;

	/**
	 * A Timed dungeon's clock: whether it runs, the seconds left on it and every second it has been given. NO VERSION
	 * RAISED: a walk saved before the clock existed reads as none given, and `ResumeEmpireDungeon` then starts one.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bTimedClockRuns = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TimedSecondsLeft = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TimedSecondsGiven = 0.0f;

	/** The gold the walk's kills have dropped, and the gold picked up in it, which Cleanup Crew pays a tenth of the
	 *  difference of at a clear. Issue #2741 slice 6b (B3). RUN RECORD VERSION 12: the upgrade step to version 12 (removed 2026-11-27) wrote 0 and 0. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int64 GoldDroppedThisWalk = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int64 GoldPickedUpThisWalk = 0;
};

/**
 * ONE FLOOR OBJECT THE PLAYER USED: the rule that placed it (`ACataclysmFloorObject::RuleKey`), the order that rule
 * placed it in (`ACataclysmFloorObject::PlacementIndex`, counted when it was placed, so not moved by an earlier one
 * being taken out of its rule's list), and the choice made. A load rebuilds the floor, which places every object again
 * in the same order, and then marks each of these used without its reward or its cost again. Issue #753, Group 3b.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedUsedObject
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Rule;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Index = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Choice;
};

/**
 * WHAT A FLOOR'S CHOICES LEFT THAT THE LIST OF USED OBJECTS DOES NOT SAY. Issue #753, Group 3b, ruled 2026-10-30:
 * - the angels Forced Tithes owes for the last floor's unpaid altar, before the beat that brings them;
 * - the Pact of Temptation's offer on this floor, which the next floor's draw avoids;
 * - whether the Divine Gate's channel finished (the gate gone) rather than only began, which restarts from nought;
 * - the War Banner's hold: whether it was held, and the seconds held toward it, progress and not a duration (Q1);
 * - Reality Rifts' gift taken and the hidden chamber's reward paid, with its three counts, the gift being a cell the
 *   player steps on and the chamber's drops being seeded, so either would pay again.
 * Every default means not saved, which is what an older file reads as.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedFloorChoices
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bTitheAngelsDue = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> PactOffer;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bDivineGateOpened = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bWarBannerHeld = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float WarBannerHeldSeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bRealityGiftTaken = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bRealityChamberRewardGiven = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RealityChamberRewardRolls = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RealityChamberRewardDrops = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RealityChamberRewardExtraDrops = 0;

	/**
	 * The Reality chamber's rift is not armed: the player was carried and has not yet stepped off both ends, so standing
	 * on an end carries nobody. False, armed, is what an older file reads as, which is today's. Issue #753, 3d-2, Q4.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bRealityChamberRiftDisarmed = false;
};

/** One coffin of Obsidian Sarcophagi, by its place in the rule's list: the paid deaths beside it and the lord. */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedCoffin
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Deaths = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bLordCame = false;
};

/** One opened Pandora's Box's waves under way: where they come from and how many have come. Issue #753, 3d-3a. */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedPandoraWaves
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector At = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Came = 0;
};

/** One creature Morale Break counts as escaped from a group: its kind and its rung. Issue #753, Group 3d-2. */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedEscapee
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Kind = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Rung = 0;
};

/**
 * One group Morale Break gave a leader, and what has happened to it. Its leader and its panicked creatures are found
 * again by their records' group and flags. The seconds since the leader fell and the seconds away are timers and are
 * not saved: the flight and the absence restart (3d-2, QB and Q3, D1). Issue #753, Group 3d-2.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedMoraleGroup
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Group = -1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FIntPoint Middle = FIntPoint(-1, -1);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bLeaderRallies = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bFallen = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bFlightOver = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bReturned = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedEscapee> Escaped;
};

/**
 * WHAT THE FLOOR'S RULE CREATURES LEFT. Issue #753, Group 3c-1, ruled 2026-10-30. Each list is by the creature's place
 * in its rule's list, which the rule fills in the floor's seeded order and never shrinks, so a rebuilt floor puts the
 * same creature at the same place. A load rebuilds the floor, and then puts each of these back without the death's
 * reward or cost: a creature recorded destroyed is destroyed with `Destroy`, which raises no death notice.
 * - the Heavenly Core destroyed, which unseals the stairs;
 * - Quarantine Breach's containment broken, and each burning patch its released creatures left, at the burn charged;
 * - the Infection Bloom destroyed (its spread is rebuilt fresh, U5);
 * - the Abyssal Rift's state: 0 waiting, 1 open, 2 closed; an open or closed rift loads closed and failed (U2), its
 *   successes being the walk's;
 * - the Infested Veins destroyed, by place, with the floor's count and whether the guardians came;
 * - the Pestilent beacons destroyed and counted, by place (U1);
 * - each Obsidian Sarcophagus's paid deaths and its lord;
 * - the Angelic statues woken, by place;
 * - the Soul Chains gates open, by the gate's index, so an opened gate does not open and pay again;
 * - Warzone Control Points' seconds held at each point and the points captured, by the point's index; a captured
 *   point's shortcut is open, which is the only way one opens (3c-2, Q1). The wave clock is a timer and is not saved:
 *   it restarts as a floor start sets it (D1);
 * - The Labrynth's gates open, by the gate's index, and the stream its swaps are drawn on, as it stands, so the swaps
 *   after a load come in the order they would have without it (3c-2, Q2). The seconds to the next swap are a timer and
 *   are not saved (D1). Read only when `bLabrynthSaved`, so an older file keeps the rebuild's gates and stream (Q3);
 * - the voidlings the Void Parasite has attached to the player;
 * - a Rift's altars on the floor that have fallen, by place (issue #51 slice B1, run record version 19).
 * Every default means not saved, which is what an older file reads as.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedFloorRuleState
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bHeavenlyCoreDestroyed = false;

	/**
	 * A Horde dungeon's last wave cleared, with the stairwell out standing (`ACataclysmDungeonGameMode::bHordeArenaCleared`).
	 * Issue #3205: a load builds the last floor again, which sends its wave in again; this says not to, and to open the
	 * stairwell. FALSE IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP, for the reason `PartialDay` gives: a field
	 * missing from a file keeps its default, and no save written before #3205 can be in a cleared arena, because until
	 * then clearing one took the player out of the dungeon.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bHordeArenaCleared = false;

	/**
	 * MARCH OF PROGRESS: this floor's Commander has been killed (`bMarchOfProgressCommanderSlain`), so the floor gets no
	 * other. Needed since a Commander that runs away under Morale Break is replaced (2026-12-23): without it a load forgot
	 * the kill, and the next one chosen paid again. FALSE IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP: a file
	 * without it loads as it did before this field.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bCommanderSlain = false;

	/**
	 * HOW FAR A HORDE WAVE HAD GOT WHEN IT WAS SAVED, on a floor whose wave walks in. Issue #3213. A load builds the
	 * floor again, which decides the same wave in the same order from the floor's seed and queues all of it; these say
	 * how much of it had already been tried (`WavePlacementsTried`), so only the rest is queued, and how many had
	 * arrived (`WaveSpawned`, the denominator of the next wave's 10% rule), and where its groups had got to
	 * (`WaveGroupsReleasedCount`, `WaveReleasedNotPlaced`). NOUGHT IS THE HONEST DEFAULT and NOT A SCHEMA VERSION
	 * BUMP: a wave in play has always tried its first placements in the call that begins it, so nought is only ever a
	 * file written before these fields, which loads as it did.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WavePlacementsTaken = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WaveSpawned = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WaveGroupsReleased = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 WaveReleasedNotPlaced = 0;

	/**
	 * THE THREE HUNTERS' WAITS, the seconds each has counted towards coming on this floor, or on this Horde arena when
	 * its wave walks into the arena already standing (issue #3227): The Reaper's (`TheReaperSecondsOnFloor`), the
	 * Corrupted Stalker's (`CorruptedStalkerSecondsOnFloor`) and the corrupted double's (`DoubleHunt.SecondsOnFloor`).
	 * Issue #3242, ruled by the coordinating session on 2026-12-09 (docs/DECISIONS.md): a load that started a wait
	 * again was a reward gained by loading, since saving and loading pushed the hunter back. A load puts each back, so
	 * the hunter comes when it would have come. NOUGHT IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP: nought is
	 * the wait every load started from before these fields, so a file written before them loads as it did.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TheReaperSecondsOnFloor = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float CorruptedStalkerSecondsOnFloor = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ConsumptionDoubleSecondsOnFloor = 0.0f;

	/**
	 * THE FLOOR'S OWN CLOCK, the seconds since the floor or Horde wave was placed (`SecondsOnThisFloor`). The floor map
	 * shows the stairs once it reaches five minutes (`UCataclysmFloorMap::StairsRevealSeconds`, the owner's request of
	 * 2026-12-16), and Rule of Chaos opens the stairs by it. Saved FOR ISSUE #3242'S REASON: a load that started it
	 * again would hide the stairs a second five minutes. NOUGHT IS THE HONEST DEFAULT and NOT A SCHEMA VERSION BUMP:
	 * nought is the clock every load started from before this field, so a file written before it loads as it did.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float FloorSecondsOnThisFloor = 0.0f;

	/** Whether the empire tree's Clean Sweep has dropped this floor's item, and how many of its Endless Ranks' chances have
	 *  been drawn here, 2027-01-01: without them a load would drop the item again and draw the chances over. THE DEFAULTS ARE
	 *  HONEST and NOT A SCHEMA VERSION BUMP: a file without them was written before there were any. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bCleanSweepPaid = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 EndlessRanksAsked = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bQuarantineBroken = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedPatch> QuarantinePatches;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bInfectionBloomDestroyed = false;

	/**
	 * ABYSSAL RIFTS SINCE THE OWNER'S REDESIGN, issue #2864: each rift this floor placed, by its place in the rule's
	 * list, which the rebuilt floor fills in the same seeded order -- the health it had left, 0 for one killed, and the
	 * seconds it had stood, which is what makes the hunters it sends stronger. Its hunters are creature records whose
	 * `RaisedBy` names the rule and whose `RaisedGroup` is the rift's place. The seconds to its next hunter are a timer
	 * and restart (D1). EMPTY MEANS NOT SAVED: the rebuilt rifts stand as placed.
	 *
	 * RUN RECORD VERSION 20. They replace `AbyssalRiftState`, the one rift's state (0 waiting, 1 open, 2 closed), which
	 * The upgrade step to version 20 (removed 2026-11-27) read and removes: a rift the player had met, open or closed, loaded closed and failed (U2),
	 * so a state other than 0 is written as every rift a floor can hold killed; 0 as nothing saved.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> AbyssalRiftHealthLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> AbyssalRiftSecondsAlive;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> VeinsDestroyed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 InfestedVeinsDestroyed = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bInfestedVeinsGuardiansCame = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> BeaconsDestroyed;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> BeaconsCounted;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedCoffin> Coffins;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> StatuesWoken;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> SoulChainsGatesOpen;

	/** Warzone Control Points: the seconds stood in each point, by its index, and the points captured. 3c-2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> WarzoneSecondsHeld;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> WarzoneCaptured;

	/** The Labrynth: whether the three below were saved; its gates open, by index; its stream's current seed. 3c-2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bLabrynthSaved = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> LabrynthGatesOpen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 GatedShortcutStreamSeed = 0;

	/** Void Parasite: the voidlings attached to the player. 3c-2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 VoidParasiteStacks = 0;

	/**
	 * Echoes of the Past: every echo of this floor is gone, so a load raises none again (3d-1, Q1). Since issue #2740
	 * each echo strikes on its own clock, and one spent before the rest is left out of `FCataclysmSavedWalk::
	 * EchoesFromLastFloor` instead; the echoes still to come rise again on the first beat after the load and wait,
	 * their clocks restarted (D1). Until #2740 this was the stage "struck or gone", when every echo struck at once.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bEchoesStruck = false;

	/**
	 * The Plaguebearer: its stacks, a cost built up (3d-1, Q2), whether one was chosen, and whether it has fallen. The
	 * seconds since the last stack are a timer and restart (D1). The bearer itself is marked on its creature record.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PlaguebearerStacks = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bPlaguebearerChosen = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bPlaguebearerFallen = false;

	/** Famished Beasts: the drops eaten on this floor, for the panel. Each eater's own is on its record. 3d-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 FamishedBeastsDropsEaten = 0;

	/**
	 * Morale Break: whether the three below were saved, so an older file keeps the rebuild's groups (QD); the groups
	 * placed so far, so a later wave never reuses a number; and each group with a leader. Issue #753, Group 3d-2.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bMoraleBreakSaved = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PackGroupsPlaced = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedMoraleGroup> MoraleGroups;

	/** Carrion Feast: the carcasses eaten on this floor, which strengthen its feeders. Issue #753, Group 3d-2. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 CarrionFeastStacks = 0;

	/**
	 * Pandora's Box: each opened box's waves under way, in the rule's order. A chaos spawn standing is a record with
	 * this index as its group; the waves not yet come are kept by how many have come, as ruled. Issue #753, 3d-3a.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedPandoraWaves> PandoraWaves;

	/**
	 * Carrion Feast: where each carcass not yet burned lies. A carcass is no creature of the floor's kinds, so no record
	 * can spawn it; it is laid again where it lay, its seconds lain starting again (QA of 3d-3, D1). Issue #753, 3d-3b.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FVector> CarrionCarcasses;

	/**
	 * Plague Convergence: whether it has begun, which is progress, so its waves come again on their cadence after a load
	 * rather than after the floor's wait; and the disease stacks, a cost built up. The seconds to the next wave are a
	 * timer and restart (D1). Issue #753, Group 3d-4a, ruled 2026-10-31 (Q1).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bPlagueConvergenceBegun = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 PlagueConvergenceStacks = 0;

	/**
	 * What three rules have counted on this floor: the deaths the Blood Altar was fed, the kills that count for the Blood Gates,
	 * and how many bearers the Infernal Seal had, of whom those that stand say which quarter they carry
	 * (`FCataclysmSavedCreature::InfernalSealQuarter`) and every other quarter is given. Until 2026-12-24 a load forgot the
	 * first two and took every bearer for dead, which opened the stairs. NOUGHT IS THE HONEST DEFAULT and NOT A SCHEMA VERSION
	 * BUMP: a file without them loads as it did.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 BloodAltarDeaths = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 BloodGatesSlain = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 InfernalSealBearers = 0;

	/**
	 * A standing Infection Bloom's spread, the points its patches lie on, and the health it has left, or -1 when no
	 * bloom stood. The rebuilt bloom stands at full health with one point. Issue #753, Group 3d-4a (Q3 a).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FVector> InfectionBloomPatchPoints;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float InfectionBloomHealthLeft = -1.0f;

	/**
	 * Whether the Corrupted Stalker stood at the save, and where. A load raises it again at once, there, with the build
	 * the floor's seed gives it and the health and potions the walk carries; its mana and cooldowns restart (D1). Issue
	 * #753, Group 3d-4b, ruled 2026-10-31 (Q2).
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bCorruptedStalkerStanding = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector CorruptedStalkerLocation = FVector::ZeroVector;

	/**
	 * The corrupted double's hunt, the floor's half: whether it hunts this floor (decided as the floor was entered, R2),
	 * whether it stood at the save, and where. A load puts the flag back after the floor is entered, so a crossing made
	 * on the saved floor still brings the double on the next one, and raises a standing double again at once where it
	 * stood, with the health and potions the walk carries. Issue #2688. RUN RECORD VERSION 2.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bConsumptionDoubleHuntsThisFloor = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bConsumptionDoubleStanding = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector ConsumptionDoubleLocation = FVector::ZeroVector;

	/**
	 * A Rift's altars on this floor that have fallen, by their place in the order the floor placed them, which a rebuilt
	 * floor repeats (`ACataclysmDungeonGameMode::PlaceTheRiftAltars`). A load destroys each again with `Destroy`, which
	 * raises no death notice, so a fallen altar stays fallen and its seal stays open. The altars of the floors above are
	 * not saved: a floor is rebuilt alone, and every one of them had fallen for the player to stand here. Issue #51 slice
	 * B1. RUN RECORD VERSION 19: the upgrade step to version 19 (removed 2026-11-27) wrote none fallen.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> RiftAltarsDestroyed;

	/**
	 * War's siege on this floor: how many its army had at the start, and the weapons destroyed, each by its gun pit's place in the
	 * plan. Nought and empty in an older file, whose siege had neither. No version change. 2027-01-01.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 SiegeArmyAtTheStart = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> SiegeWeaponsDestroyed;

	/**
	 * A Hollow's seals on this floor, by the order they were placed in: the seconds each had been held, how many of its waves
	 * had come and how many of their creatures had risen, and whether it was shut. EMPTY, AS IN AN OLDER FILE, leaves the rebuilt floor's seals open. No version
	 * change. 2026-12-23.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> HollowSealSecondsHeld;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> HollowSealWaves;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> HollowSealRisen;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<bool> HollowSealShut;

	/**
	 * Whether this floor of a Rift or a Hollow was finished and dropped its item, so a load drops no second one. An older
	 * file reads as not: a Rift's floor finished before it was written drops its item after the load. 2026-12-23.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bQuestFloorFinished = false;

	/**
	 * THE DEATH ARENA'S HEADSTONES, each by its place in `FCataclysmGraveyardHeadstones::Places`, which the rebuilt
	 * graveyard places in the same order: its state (0 inactive, 1 active, 2 broken), and for an active one its maximum
	 * health and the health it has left. With them, how many activations the fight has made and the current seed of the
	 * stream it draws from, so a load neither stands a broken headstone up again nor draws a new order. EMPTY MEANS NOT
	 * SAVED: the rebuilt headstones stand as placed, all inactive, and the boss's health draws them again. No version
	 * change: an older file holds no graveyard fight, which did not exist before the Death boss's slice 2.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> HeadstoneStates;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> HeadstoneMaxHealth;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> HeadstoneHealthLeft;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 HeadstoneActivations = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 HeadstoneStreamSeed = 0;

	/**
	 * THE SECONDS TO EACH HEADSTONE'S NEXT RISEN, in the same order, -1 where none is due (`FCataclysmGraveRisen`). The
	 * Risen themselves are creature records tagged `GraveRisen`. EMPTY MEANS NOT SAVED: every active headstone starts
	 * its clock again. No version change, for the reason above: slice 2b of the Death boss.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> HeadstoneRaiseSecondsLeft;

	/**
	 * THE DEATH BOSS'S SOULS, 0 to 4 (`ACataclysmGraveGatekeeperCharacter`). -1 MEANS NOT SAVED: no Death boss on the
	 * floor, or a file from before slice 3a, and the boss keeps the 2 it starts with. No version change.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 GraveGatekeeperSouls = -1;

	/**
	 * THE VOID NEXUS'S FIGHT (`ACataclysmVoidNexusCharacter::FightToSave`): the seconds it had run, and its dark seals by
	 * their number, the longest dark first. BELOW NOUGHT MEANS NOT SAVED: no Void Nexus on the floor, one whose fight had
	 * not begun, or a file from before 2026-12-22, and its fight begins anew with every seal lit. No version change.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float VoidNexusFightSeconds = -1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<int32> VoidNexusDarkSeals;
};

/** A list of gameplay tags by their names, for a list that has one such list for each of its entries. */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedTagNames
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FName> Names;
};

/**
 * The floor being fought on, as it stands.
 *
 * `Floor` IS ZERO WHEN NOBODY IS IN A DUNGEON, which is the ordinary case: a
 * party standing in a city has no floor. Floors are counted from 1, so zero
 * cannot be mistaken for the first one, and a record whose floor is zero should
 * have no creatures in it.
 */
/**
 * ONE MINION, GADGET OR TRAP A PLAYER COMMANDS, as it stood at the save. Ruled by the owner on 2026-12-04, choosing
 * "Keep them (Recommended)": "On a load in a dungeon, gadgets and summoned minions come back where they stood, with
 * their health and the Fervour they hold, as thralls already do. Quitting then costs you nothing." Written by
 * `FCataclysmSaveGather::MinionFrom` and put back by `FCataclysmSaveApply::MinionInto`, after the character, as a thrall
 * is re-linked.
 *
 * NO OWNER IS STORED. Every way a minion is made names a player as its summoner, so the load names the loading player.
 *
 * WHAT IS NOT HERE, ON PURPOSE: the moment each interval clock last fired (a volley, a cast, a copy, a taunt beat).
 * They restart at the load, as every creature "resumes from a still moment" (`docs/Save_System_Design.md`). And the
 * kinds a later change brings back (`FCataclysmSaveGather::IsAMinionTheSaveKeeps` names them).
 *
 * A NEW STRUCT ON THE FLOOR RECORD, NOT A VERSION BUMP: a file without `FCataclysmSavedFloor::Minions` reads back an
 * empty list, which is what every older file held.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedMinion
{
	GENERATED_BODY()

	/** Which row of `game/Data/MinionTypes.csv` it was made from, as `ACataclysmMinion::TypeName` holds it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FString TypeName;

	/** Its type tags by name, as it held them (a permanent minion adds `Minion.Permanent`). Names, because a tag container's own fields are not marked for saving. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FName> TypeTags;

	/** Its place in the order minions were made: the load makes them oldest first, so the oldest is still the oldest. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int64 SpawnOrder = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector Location = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FRotator Rotation = FRotator::ZeroRotator;

	/** Its size: a husk and a raised giant are drawn larger. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector Scale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float Health = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float MaxHealth = 0.0f;

	/** The share of its summoner's shield Shared Blood gave it, and its full figure. Nought for most. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float EnergyShield = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float MaxEnergyShield = 0.0f;

	/** Whether what it hits is set alight, as its maker said at the spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bBurnsWhatItHits = false;

	/** What one of its own blows deals before its summoner's rows, which some makers scale after the spawn. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float OwnDamagePerHit = 0.0f;

	/** The Fervour it holds back, and what passive nodes add on top (`ACataclysmCharacterBase::ExtraReservedFervour`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ReservedFervour = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ExtraReservedFervour = 0.0f;

	/** Seconds of life it had left; nought for one that never expires (the engine's life span of nought). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float LifeSecondsLeft = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float GrantedLifetimeSeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 TimesLifetimeRenewed = 0;

	/** The skill that made it, by its row, and that skill's level factor at the making. None and 1 for one no skill made. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName SummoningSkillRow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float LevelFactorOnCreatures = 1.0f;

	/** A converted slot's gadget: the slot whose skill it casts. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	ECataclysmAbilitySlot SkillGadgetSlot = ECataclysmAbilitySlot::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SkillGadgetSecondsStanding = 0.0f;

	/** A skill trap: its slot, whether it is armed, and the seconds it had left to arm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	ECataclysmAbilitySlot SkillTrapSlot = ECataclysmAbilitySlot::None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSkillTrapArmed = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SkillTrapSecondsToArm = 0.0f;

	/**
	 * How many times it has gone off, and whether Reinforced Housing's reserve is held on it: `ACataclysmMinion::
	 * SkillTrapTriggersMade` and `bReinforcedHousingHeld`, since 2026-12-21, so a loaded trap still waits out its 3
	 * seconds, keeps the damage its earlier triggers gave it, and does not reserve a second time. NO VERSION RAISED: a trap
	 * saved before reads as one that has not gone off, as every loaded trap did.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 SkillTrapTriggersMade = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bReinforcedHousingHeld = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSkillTrapUnreserved = false;

	/**
	 * What it deals more because the oldest traps made room for it, and whether it is a copy its player did not place:
	 * `ACataclysmMinion::MadeRoomMorePercent` and `bIsATrapCopy`, since 2026-12-21. NO VERSION RAISED: a trap saved before
	 * reads as one that made no old trap go and was placed.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float MadeRoomMorePercent = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bIsATrapCopy = false;

	/** A trap that casts its skill's own row: the row, and whether it is the blast a move or a volley leaves (`UCataclysmSkillTemplate::RowForALeftTrap`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSkillTrapCastsItsOwnRow = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName SkillTrapOwnRow;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSkillTrapOwnRowIsALeftTrap = false;

	/**
	 * Whether a worn row keeps that trap standing for each enemy once, instead of being used up by the first
	 * (`ACataclysmMinion::StayForEachEnemyOnce`, Gut Wire's WAR-DAG-H-2, 2026-12-21): its own row does not say so. NO
	 * VERSION OF ITS OWN: a file written before it reads as false, which every such trap was. WHOM IT HAS CUT IS NOT KEPT, as
	 * it is not for the trap Vanishing Trap leaves, so a loaded one may cut an enemy a second time.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bSkillTrapStaysForEach = false;

	/**
	 * A trap its player wears (`ACataclysmMinion::WearOn`, Snare Line's skill enchantment WAR-WHP-S-2): the seconds after
	 * which it is armed again, nought for a trap that stands where it was placed, and how high above its wearer it is kept.
	 * Until 2026-12-23 neither was saved, so a load left the trap standing on the floor. NO VERSION OF ITS OWN: a file
	 * written before holds none, and nothing in it says whether a trap was worn, so that trap stays on the floor once more.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SkillTrapWornRearmSeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SkillTrapWornHeightCm = 0.0f;

	/** Gadgets bolted onto it: each held attack's slot and figure, and how many gadgets it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<ECataclysmAbilitySlot> BoltedAttackSlots;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> BoltedAttackFigures;

	/** The seconds each held attack pins what it strikes. A FILE WRITTEN BEFORE 2026-12-23 HAS NONE, and its held attacks pin nobody. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> BoltedAttackPins;

	/** The damage over time each held attack lays (Bolt Turret's Bleed). A FILE WRITTEN BEFORE 2026-12-23 HAS NONE, as above. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedTagNames> BoltedAttackDamageOverTime;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 GadgetsBoltedIn = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float EmpoweredFervour = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float OverclockFervourDrained = 0.0f;

	/** Whether it has already been spared a lethal blow once, so a load does not give it a second. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bJuryRigged = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SpawnedMaxHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ExplosionRadiusCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TauntRadiusCm = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TauntEverySeconds = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bWidensSummonersSiphon = false;

	/** What its blows lay, as the skill that made it taught it (`UCataclysmSkillTemplate::TeachTheRowsEffectsTo`). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FName> EffectTagsItsBlowsLay;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<float> EffectSecondsItsBlowsLay;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float EffectMagnitudeItsBlowsLay = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName EffectDamageTypeItsBlowsLay = NAME_None;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FName> DamageOverTimeTagsItsBlowsLay;

	/** The seconds its blows pin what they strike (Ballista's, 2026-12-23). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float PinSecondsItsBlowsLay = 0.0f;

	/** The way a trap's player was aiming when it was placed, which a wire lies across (Gut Wire, 2026-12-23). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FVector SkillTrapFacing = FVector::ZeroVector;

	/** Seconds since it rose from a dying creature, or a negative number if it never did. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float SecondsSinceRisen = -1.0f;

	/** The Necromancer's army mark (`UCataclysmArmyMark`), when it carries one: whether it rose from the dead, and the figures its live health is kept from. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bHasArmyMark = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bRaisedFromTheDead = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bHealthKeptLive = false;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float TypeHealth = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float HealthFromRows = 0.0f;

	/**
	 * The share of its type row's health and of its blow it was raised with (`UCataclysmArmyMark::HealthShare` and
	 * `DamageShare`), 2026-12-21: a permanent Bone Reaper raised at 60% keeps it after a load. NO VERSION OF ITS OWN: a
	 * file written before it reads as 1, which every permanent minion was raised at until then.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float HealthShare = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float DamageShare = 1.0f;

	/**
	 * The rung of the enemies' rarity it took from the remains it was raised on (`UCataclysmArmyMark::RaisedAtRarityStep`,
	 * Grave Robber, 2026-12-21), which its reserve is priced by when its skill's level rises. NO VERSION OF ITS OWN: a file
	 * written before it reads as 0, which every minion rose at until then. Its size is `Scale`.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 RaisedAtRarityStep = 0;

	/**
	 * Between how many the Fervour one of its skill's reserves was shared as it rose (`UCataclysmArmyMark::
	 * ReserveSharedBetween`), so a level its skill gains after a load prices it as one before does. No version of its own,
	 * as the two shares above: a file written before it (2026-12-21) reads as 1, and a reserve already lower is kept.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	float ReserveSharedBetween = 1.0f;

	/**
	 * What chose its body among several that fit it alike (`ACataclysmMinion::BodyNumber`), so that it wears the same one after a
	 * load. NO VERSION OF ITS OWN: a file written before it (2026-12-23) reads as 0, which no minion has, and `SpawnOrder` above is
	 * the number its body was chosen by then.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int64 BodyNumber = 0;
};

USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSavedFloor
{
	GENERATED_BODY()

	/** Which dungeon the floor belongs to, or None when nobody is in one. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FName Dungeon;

	/** Which floor of it, counted from 1. Zero means nobody is in a dungeon. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 Floor = 0;

	/**
	 * Whether the floor is the dark floor a fall into a chasm leads to (`Void_Those_in_the_Dark`). Issues #1820
	 * and #41, 2026-10-09.
	 *
	 * WHY `Floor` ALONE CANNOT SAY. The dark floor carries the number of the floor its stairs lead to, two
	 * deeper than the floor fallen from or the dungeon's final floor. So `Floor` on the dark floor and `Floor`
	 * on the floor it leads to are one number, and without this a record made on the dark floor would read back
	 * as the ordinary floor of that number: the two floors gained and the dark floor skipped.
	 *
	 * NOTHING READS IT BACK YET. Loading a save is not built (issue #753). Whoever builds it must put this and
	 * `DarkFloorFellFrom` back on the dungeon game mode BEFORE the floor is built, because the dark floor is
	 * built from the dungeon's seed mixed with a salt only while the game mode's flag is set.
	 *
	 * FALSE IS THE DEFAULT AND WHAT A FILE WITHOUT THE FIELD READS BACK AS, which is what it meant when that
	 * file was written. A field added with a sensible default is not a schema version bump:
	 * `docs/Save_System_Design.md` section 5.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	bool bOnTheDarkFloor = false;

	/** The number of the floor the player fell from to reach the dark floor. Nought when not on it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	int32 DarkFloorFellFrom = 0;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedCreature> Creatures;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedGroundItem> GroundItems;

	/** The floor objects the player used, and what else the floor's choices left. Issue #753, Group 3b. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedUsedObject> UsedObjects;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FCataclysmSavedFloorChoices Choices;

	/** What the floor's rule creatures left. Issue #753, Group 3c-1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	FCataclysmSavedFloorRuleState RuleState;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedCharacterPlacement> Characters;

	/** The minions, gadgets and traps the player commanded (`FCataclysmSavedMinion`). Empty in an older file. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, SaveGame, Category = "Cataclysm|Save")
	TArray<FCataclysmSavedMinion> Minions;

	/** Whether anybody is on a floor at all. */
	bool IsOccupied() const { return Floor > 0; }
};

/**
 * The account record: what every character in one partition shares.
 *
 * ONE PER PARTITION, AND THERE ARE SIX. Population times lethality mode, from
 * `docs/Save_System_Design.md` section 3 and `UCataclysmSavePartition`. A Solo
 * Self-Found character has no account record at all; its empire upgrade points
 * and its private stash live in its own character record.
 *
 * IT CARRIES THE PARTITION IT BELONGS TO. The slot name already says it, but a
 * file can be copied into the wrong slot by hand, and a record that names its
 * own partition can be checked against the slot it was read from. Without that,
 * a Hardcore account record dropped into the Standard slot would quietly become
 * the Standard tree.
 *
 * THE EMPIRE UPGRADE TREE ALLOCATION IS HERE SINCE VERSION 4 (`EmpireTree`, issue #2741 slice 1b). This said it was
 * deliberately absent, because nothing in the game read the tree, until the tree became game data in slice 1a and its
 * buying rules were written (`UCataclysmEmpireTree`). The banked points are here because the game banks them: a
 * defeated dungeon's award, since issue #52's first slice.
 *
 * VERSION 8 SINCE 2026-11-24. The account counts the tier 1 gold spent at the forge across runs
 * (`GoldSpentAtTheForge`, #47 slice F6a), which Treasury Synergy reads, and the upgrade step to version 8 (removed 2026-11-27) wrote 0 into an account
 * written at 7: the count starts at this build, as Reinvestment's did (Q5, as V5).
 *
 * VERSION 7 FROM 2026-11-22. The account counts the tier 1 gold spent on city upgrades across runs
 * (`GoldSpentOnCityUpgrades`, issue #2741 slice 9), which Reinvestment reads, and the upgrade step to version 7 (removed 2026-11-27) wrote 0 into an
 * account written at 6: the count starts at this build (V5).
 *
 * VERSION 6 FROM 2026-11-21. The account's empire tree holds Imperial Prowess's one extra option of an earlier centre
 * milestone (`FCataclysmPassiveAllocation::ExtraOptionNode` and `ExtraOption`, issue #2741 slice 8), and
 * The upgrade step to version 6 (removed 2026-11-27) wrote none into an account written at 5: nothing could take one before the fields existed.
 *
 * VERSION 5 FROM 2026-11-20. The account holds a gold debt beside its balance (`GoldOwed`, `GoldOwedEachDay`, issue
 * #2741 slice 6e): the owner ruled that day, "no gold debt unless there's an option for it in the empire tree", and
 * Global Credit and Sovereign Loans are those options. The upgrade step to version 5 (removed 2026-11-27) wrote nothing owed into an account written at
 * 4: nothing could be bought on credit before the fields existed.
 *
 * VERSION 4 SINCE 2026-11-18. The account holds what its empire upgrade tree has bought (`EmpireTree`, issue #2741
 * slice 1b), and the upgrade step to version 4 (removed 2026-11-27) wrote an empty tree into an account written at 3: nothing could be bought before the
 * field existed. The coordinating session gave gold version 3 and the tree version 4 the same day.
 *
 * VERSION 3 SINCE 2026-11-18. The account holds its gold (`Gold`, issue #2742), and the upgrade step to version 3 (removed 2026-11-27) wrote a
 * balance of 0 into an account written at 2: nothing dropped gold before the field existed. The empire upgrade tree
 * (issue #2741) takes version 4, ruled by the coordinating session on 2026-11-18.
 *
 * VERSION 2 SINCE 2026-11-03. `EmpireUpgradePoints` was a whole number and is a
 * double, because an award is a fraction -- an ordinary dungeon is worth 1 point
 * times the share of the population living -- and the coordinating session ruled
 * that fractions are banked rather than rounded away. The upgrade step to version 2 (removed 2026-11-27) wrote a
 * version 1 file's whole number back as the same number. Issue #52.
 */
UCLASS(BlueprintType)
class CATACLYSM_API UCataclysmAccountSave : public UCataclysmSaveRecord
{
	GENERATED_BODY()

public:
	static const FName TypeName;
	static constexpr int32 SchemaVersionNow = 8;

	virtual FName RecordType() const override { return TypeName; }
	virtual int32 CurrentSchemaVersion() const override { return SchemaVersionNow; }

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	ECataclysmLethality Lethality = ECataclysmLethality::Standard;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	ECataclysmPopulation Population = ECataclysmPopulation::Offline;

	/**
	 * Empire upgrade points banked and not yet spent.
	 *
	 * EARNED INTO A PARTITION AND NOT INTO A CHARACTER. `docs/Cataclysm_GDD_v2.md`,
	 * "Difficulty Options": a point earned by a character is earned into that
	 * character's lethality mode, and is shared with every other character in the
	 * same mode and population.
	 *
	 * A FRACTION IS KEPT, NOT ROUNDED AWAY: ruled by the coordinating session on
	 * 2026-11-03 under the owner's delegation of unstated numbers. Rounding each
	 * award down would erase most ordinary dungeons' awards, which are 1 point
	 * times a population share below one. The empire screen shows it rounded down
	 * to a tenth (`UCataclysmEmpireMapLayout::EmpirePointsText`). The empire
	 * upgrade tree spends it, one whole point a node point, into `EmpireTree`
	 * below (`UCataclysmGameInstance::BuyEmpireTreePoint`, issue #2741 slice 1b),
	 * and a respec puts every spent point back. RECORD VERSION 2; it was an
	 * `int32` at version 1. Issue #52.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double EmpireUpgradePoints = 0.0;

	/**
	 * The partition's gold: one balance per lethality mode and population, which nothing moves between. Issue #2742.
	 *
	 * `docs/Cataclysm_GDD_v2.md`, Storage: "Gold is held by the account, once per lethality mode ... and nothing moves
	 * between them", and it is a balance rather than an item, so it is here and not in `Stash`. Picking a pile up adds
	 * to it (`UCataclysmGameInstance::AddGoldFor`). A Solo Self-Found character's gold is its own, in its character
	 * record (`UCataclysmCharacterSave::Gold`), and never here. A WHOLE NUMBER, AND 64 BITS: a late tier walk is worth
	 * about 210,000 and the design's treasury nodes reach into the millions. RECORD VERSION 3.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 Gold = 0;

	/**
	 * The gold the partition owes for a city upgrade bought on credit, and the part of it taken from `Gold` each day
	 * that passes. Issue #2741 slice 6e, the owner's ruling of 2026-11-20 ("no gold debt unless there's an option for it
	 * in the empire tree"): only Global Credit and Sovereign Loans make a debt, `Gold` never goes below nought, and the
	 * debt is paid down first by gold picked up from the floor (D3) and, with Sovereign Loans, by a tenth of it a day
	 * (D4). `UCataclysmGameInstance::GoldOwedBy` reads them. A Solo Self-Found character's are in its character record.
	 * RECORD VERSION 5.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 GoldOwed = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 GoldOwedEachDay = 0;

	/**
	 * The tier 1 gold spent on city upgrades by the mode's characters, across runs: each accepted purchase's price
	 * charged over its run's gold scale (V4, V20), UNROUNDED, a double as the empire points bank is, so the division
	 * loses nothing (the coordinating session's V20 ruling). Reinvestment reads it; it is counted whether the node is
	 * held or not (V5). `UCataclysmGameInstance::GoldSpentOnCityUpgradesBy` reads it. A Solo Self-Found character's is
	 * in its character record. Issue #2741 slice 9. RECORD VERSION 7.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double GoldSpentOnCityUpgrades = 0.0;

	/**
	 * The tier 1 gold spent at the forge by the mode's characters, across runs: each done craft's price charged over its
	 * run's gold scale, UNROUNDED, a double as `GoldSpentOnCityUpgrades` is (#47 slice F6a, Q5, as V4 and V20). Treasury
	 * Synergy reads it; it is counted whether the node is held or not. `UCataclysmGameInstance::GoldSpentAtTheForgeBy`
	 * reads it. A Solo Self-Found character's is in its character record. RECORD VERSION 8.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double GoldSpentAtTheForge = 0.0;

	/**
	 * WHAT THE MODE'S CHARACTERS HAS LEARNED BY DISMANTLING: each affix row's known tier, 1 to 7, keyed by its row in
	 * `game/Data/Affixes.csv`; a row not named is not learned. Crafting slice 3, issue #2919: "Learning Recipes by
	 * Dismantling" in `docs/Cataclysm_GDD_v2.md`. Kept beside the gold it is learned with, per lethality partition; a Solo Self-Found character's is in its character record. `UCataclysmGameInstance::LearnedAffixTiersBy` reads it.
	 *
	 * NO VERSION OF ITS OWN. A file written before it has no such field and reads as nothing learned, which is the owner's
	 * "Start empty" for old saves, so the record's version is not raised (`docs/Save_System_Design.md` section 5; the
	 * coordinating session, 2026-12-17).
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TMap<FName, int32> LearnedAffixTiers;

	/**
	 * THE ENCHANTMENTS THE MODE'S CHARACTERS HAVE LEARNED BY DISMANTLING: each a benefit row of
	 * `game/Data/EnchantmentsPositive.csv`, sorted, each once; a row not named is not learned. The drawbacks
	 * are never learned; a set's rows are since 2026-12-30. Crafting slice 4, issue #2919: "Learning Recipes by Dismantling" in
	 * `docs/Cataclysm_GDD_v2.md`. Kept beside `LearnedAffixTiers`, per lethality partition; a Solo Self-Found character's
	 * is in its character record. `UCataclysmGameInstance::LearnedEnchantmentsBy` reads it.
	 *
	 * NO VERSION OF ITS OWN, as `LearnedAffixTiers` has none: a file written before it reads as nothing learned, the
	 * owner's "Start empty".
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FName> LearnedEnchantments;

	/**
	 * What the partition's empire upgrade tree has bought: each node's points, and which option each centre capstone
	 * took. Issue #2741 slice 1b. RECORD VERSION 4.
	 *
	 * THE CLASS TREES' STRUCT, NOT A TWIN OF IT. A node, its points and a chosen option is the whole of what either tree
	 * keeps, and `UCataclysmEmpireTree`'s rules already take this struct. The node names are the rows of
	 * `game/Data/EmpireTreeNodes.csv` (`basic_0000000w`, `capstone_0000000m`).
	 *
	 * ONCE PER PARTITION, BESIDE THE BANK IT IS BOUGHT WITH. `docs/Cataclysm_GDD_v2.md`, Empire-Wide Upgrades: the points
	 * "persist through all runs -- including failed ones", earned into a lethality mode and shared by its characters, so
	 * what they buy is the partition's too. A Solo Self-Found character's tree is its own, in its character record
	 * (slice 1c). `UCataclysmGameInstance::EmpireTreeHeldBy` is the one place that says which tree a character has.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmPassiveAllocation EmpireTree;

	/**
	 * How many respecs of the partition's empire upgrade tree are free: one costs no days and is used before a paid
	 * one (`UCataclysmGameInstance::RespecEmpireTree`). The owner's yes of 2026-12-30: the tree's circles put to sleep
	 * nodes an account bought to work at once, so every account that existed that day has one.
	 *
	 * 1 IN A FILE THAT DOES NOT HOLD IT, which is every account saved before 2026-12-30: a field a file lacks keeps
	 * this default, so the record stays at version 8. A NEW ACCOUNT HAS NONE: `UCataclysmGameInstance::AccountFor` sets
	 * 0 in the record it makes for an empty slot.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 FreeEmpireTreeRespecs = 1;

	/**
	 * Which making of the nodes the tree was last loaded with (`UCataclysmEmpireTree::NodesMadeNow`). 1 IN A FILE THAT DOES NOT
	 * HOLD IT, which is every account saved before 2027-01-01: loading it gives one free respec again and raises this, so it
	 * gives it once. The record stays at version 8.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 EmpireTreeNodesMade = 1;

	/**
	 * The characters belonging to this partition, by identifier.
	 *
	 * AN ACCOUNT'S 24 CHARACTER SLOTS ARE ONE POOL ACROSS ALL SIX PARTITIONS, so
	 * this list is not capped at 24 on its own. Issue #577 and
	 * `tools/tests/test_character_slots.py` carry that rule.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FGuid> Characters;

	/**
	 * The shared stash: 600 slots in six tabs, held once per partition.
	 *
	 * THE LARGEST THING IN THE FORMAT, which section 3 warns implementers about.
	 * Nothing fills it yet -- there is no stash in the game -- but the slot type
	 * is the one the carried inventory already uses, because the design gives the
	 * stash the same rule: one item to one slot, materials stacking by name.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmCarriedSlot> Stash;
};

/**
 * One worn item and the slot it is worn in.
 *
 * THE SLOT IS STORED BY NAME, NOT BY POSITION, which is the one way this differs
 * from the carried bag. The bag's position is what a player arranged, so it is
 * saved as the whole array. A worn item's position in the equipment's array is
 * only `ECataclysmGearSlot`'s order, and a slot added to the enum or moved in it
 * would put every saved item in the wrong slot on load with no error. The JSON
 * writes an enum by its name -- "Weapon1" -- so a named slot survives both.
 * Ruled 2026-09-24.
 */
/**
 * One skill's experience, as the character record keeps it: the row of `game/Data/WeaponSkills.csv` the skill was made
 * from, and the total experience it has earned. Issue #2764. A double, because a kill's experience is split among the
 * skills that hurt it by the share each removed, and the shares are fractions.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmSkillExperience
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FName SkillRow;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double Experience = 0.0;
};

USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmWornItem
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	ECataclysmGearSlot Slot = ECataclysmGearSlot::Count;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmItem Item;
};

class ACataclysmPlayerCharacter;
class ACataclysmPlayerState;

/**
 * A player character's build, as values: what it wears and every number of its own that its stat line is made from.
 * Issue #2688, slice 2a, for the corrupted double that hunts a character past the Consumption Threshold.
 *
 * THE PLAYER'S OWN NUMBERS, ruled by the coordinating session on 2026-11-02 (R3): the worn items exactly as they are,
 * with their rolled values and gear levels, and the character's own level, class, attribute points, passive points
 * and skill choices. Nothing is rescaled to a tier and nothing is rolled again.
 *
 * SAVED WITH THE CHARACTER, the owner's decision of 2026-11-02 (O4): the double is the character as it was at the
 * crossing, so `ACataclysmPlayerCharacter::WearPastTheThreshold` captures one after the crossing equip, the player
 * state holds it beside the mark, and the character record keeps it (`UCataclysmCharacterSave::ConsumptionBuild`,
 * schema version 6, slices 2b and 2c). Every field is `SaveGame`, the items as the record already writes them
 * (`FCataclysmWornItem`), the rest plain values. DEFINED HERE AND NOT IN `Character/CataclysmPlayerBuild.h` because the
 * character record holds one; its functions are in `CataclysmPlayerBuild.cpp`.
 *
 * THE WHOLE PASSIVE ALLOCATION, NOT A REDUCED COPY, with the points earned apart from gear beside it. What counts of the
 * allocation is decided by `UCataclysmEquipmentComponent::RefreshAttributesAs`, the one place that gathers every stat
 * source (issue #1054), from the class points the worn rows grant there; the player's own refresh decides it the same
 * way from the same figures.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmPlayerBuild
{
	GENERATED_BODY()

	/** Every worn item with the slot it is worn in. A two-handed weapon is one entry, in the first weapon slot. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	TArray<FCataclysmWornItem> Worn;

	/** The character's level. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	int32 Level = 1;

	/** A `ClassStats` class line: `UCataclysmPlayerClassStats::ChosenClass`, which is what a player's refresh applies. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	FString ClassName;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	FCataclysmAttributePoints SpentAttributePoints;

	/** The damage type chosen at creation: what a weapon with no damage types counts as carrying, and the fill order's first. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	FName CreationDamageType;

	/** The player's chosen skills, as `ACataclysmPlayerState::GetSkillAssignment` holds them. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	TArray<FCataclysmSkillChoice> SkillAssignment;

	/**
	 * What each other key held by default, as `ACataclysmPlayerState::GetRememberedDefaults` holds them. Issue #837
	 * slice 1, ruled by the coordinating session on 2026-11-24: a double holds the keys the player actually had, so its
	 * fill reads these after the choices, as the player's does. In the character record from its version 17
	 * (the upgrade step to version 17 (removed 2026-11-27) wrote an empty list into a held build that lacks it).
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	TArray<FCataclysmSkillChoice> RememberedDefaults;

	/** Every point spent in the passive trees, as the player state holds it. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	FCataclysmPassiveAllocation PassiveAllocation;

	/**
	 * The passive points earned apart from gear: `ACataclysmPlayerState::PassivePointsEarnedWith(0)`, the level's, the
	 * bosses' and those an allocation was handed with. The class points the worn rows grant are added where the build
	 * is applied.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Build")
	int32 PassivePointsBesidesGear = 0;

	/**
	 * A live player character's build: its worn items, its state's numbers and its skill choices. What the capture at
	 * the crossing calls. With no player state, the worn items alone, at
	 * `UCataclysmPlayerClassStats::ChosenLevel` and `ChosenClass`, as a refresh without a state applies them.
	 */
	static FCataclysmPlayerBuild Of(const ACataclysmPlayerCharacter& Player);

	/**
	 * The numbers a player state holds, and no items and no skill choices: what
	 * `UCataclysmEquipmentComponent::RefreshAttributes` reads of the player before it gathers. One function, so the
	 * player's refresh and a build taken from the player read the state in the same place.
	 */
	static FCataclysmPlayerBuild NumbersOf(const ACataclysmPlayerState& State);

	/** `Worn` in the shape `UCataclysmEquipmentComponent::RestoreWornGear` takes. */
	TArray<TPair<ECataclysmGearSlot, FCataclysmItem>> WornPairs() const;
};


/**
 * The character record: what belongs to one character and travels with it.
 *
 * IT SURVIVES A FAILED RUN. Issue #315 settled that nothing in the design
 * destroys a character, so this record is never deleted as a consequence of
 * play. Losing the capital, dying in the Last Stand and being killed by the
 * corrupted double all cost the run and not the character.
 *
 * WHAT IS DELIBERATELY ABSENT: a Solo Self-Found character's private empire
 * tree allocation. It needs a shape that does not exist in the game yet, and
 * section 5 says adding a field later with a sensible default is not a version
 * bump, so waiting costs nothing and guessing costs a version bump.
 *
 * THE 19 EQUIPPED SLOTS LEFT THAT LIST ON 2026-09-24, as `WornGear`, once
 * `UCataclysmEquipmentComponent` was a source for them. The list said 18; the
 * enum has 19. Recorded on issue #753 as a precondition for loading.
 *
 * THREE THINGS LEFT THAT LIST IN TWO DAYS, each on the day the running game
 * first produced it: the attribute allocation on 2026-08-24, the two character
 * creation choices on 2026-08-25, and the passive tree allocation the same day.
 * All three are issue #50.
 */
UCLASS(BlueprintType)
class CATACLYSM_API UCataclysmCharacterSave : public UCataclysmSaveRecord
{
	GENERATED_BODY()

public:
	static const FName TypeName;

	/**
	 * 19 SINCE 2026-12-03. The skills page item: which held weapon TYPE the player chose to give the basic attack
	 * (`BasicAttackWeaponType`), None for no choice. No upgrade step: only the exact version loads (the owner's ruling
	 * of 2026-11-27), so a character written at 18 does not load.
	 *
	 * 18 FROM 2026-11-25. #47 slice F6a: a Solo Self-Found character counts the tier 1 gold it has spent at the
	 * forge across runs (`GoldSpentAtTheForge`), which Treasury Synergy reads, and the upgrade step to version 18 (removed 2026-11-27) wrote 0.
	 *
	 * 17 FROM 2026-11-24. Issue #837 slice 1: what each key held by default after the last fill,
	 * `RememberedDefaults`, so a loaded character's keys stay as they were (the owner's Q1, "Approve all three
	 * (Recommended)"). The upgrade step to version 17 (removed 2026-11-27) wrote an empty list, which is what a character written before it held.
	 *
	 * 16 FROM 2026-11-24. Issue #2849: the 48 carried slots hold gear only, and the carried crafting materials and gems
	 * are two lists of their own, `CarriedMaterials` and `CarriedGems`, one stack per material and one per gem and
	 * rarity. The upgrade step to version 16 (removed 2026-11-27) moved each stack out of `CarriedSlots` into its list and blanks its cell, so every
	 * piece of gear keeps its cell. The owner's ruling of that day: "One cell per kind, no limit (Recommended)".
	 *
	 * 15 FROM 2026-11-24. An item records the gear level and the difficulty tier it arrived at
	 * (`FCataclysmItem::GearLevelAtDrop`, `TierAtDrop`, issue #2848 slice S2), so a dismantle refunds only the upgrade
	 * levels the player paid for. The upgrade step to version 15 (removed 2026-11-27) wrote -1 and 0, "not known", on every item: nothing recorded it
	 * before. A VERSION AND NOT A DEFAULT, ruled by the coordinating session on 2026-11-24, by
	 * `game/Tests/SaveFixtures/README.md`: from issue #1472 on, a field added to a record takes a version.
	 *
	 * 14 FROM 2026-11-22. A Solo Self-Found character counts the tier 1 gold it has spent on city upgrades across runs
	 * (`GoldSpentOnCityUpgrades`, issue #2741 slice 9), as the account record does at its version 7. The upgrade step to version 14 (removed 2026-11-27)
	 * writes 0: the count starts at this build (V5).
	 *
	 * 13 FROM 2026-11-22. Issue #46, slices G2 and G3: an item's `Sockets` is a list of typed sockets, each holding a
	 * gem or none, where it was a count, and a carried or stashed slot may hold a stack of one gem at one rarity (`Gem`,
	 * `GemRarity`). The upgrade step to version 13 (removed 2026-11-27) wrote each saved count of N as N empty sockets that fit any type, as the
	 * coordinating session ruled on 2026-11-21, and no gem in every slot: nothing could hold a gem before.
	 *
	 * 12 FROM 2026-11-21. Each of the character's three allocations holds Imperial Prowess's one extra option
	 * (`FCataclysmPassiveAllocation::ExtraOptionNode` and `ExtraOption`, issue #2741 slice 8); only a Solo Self-Found
	 * character's own empire tree uses it. The upgrade step to version 12 (removed 2026-11-27) wrote none: nothing could take one before.
	 *
	 * 11 FROM 2026-11-20. A Solo Self-Found character holds its own gold debt beside its own gold (`GoldOwed`,
	 * `GoldOwedEachDay`, issue #2741 slice 6e), as the account record does at its version 5. The upgrade step to version 11 (removed 2026-11-27) wrote
	 * nothing owed: nothing could be bought on credit before.
	 *
	 * 10 SINCE 2026-11-19. A skill levels as it is used (issue #2764, ruled by the project owner that day): each skill's
	 * total experience is kept, by skill row, in `SkillExperience`, and its level is worked out from it and the
	 * character's level on load. The upgrade step to version 10 (removed 2026-11-27) wrote an empty list: no skill had earned any before.
	 *
	 * 9 SINCE 2026-11-18. A Solo Self-Found character banks and spends its own empire upgrade points (issue #2741 slice
	 * 1c): the owner reversed the coordinating session's C8 that day ("Include them"). `PrivateEmpireUpgradePoints` was a
	 * whole number and is a double, because an award is a fraction, as the account record's bank became at its version 2;
	 * and `PrivateEmpireTree` holds what the character's own tree has bought. The upgrade step to version 9 (removed 2026-11-27) wrote the same points
	 * back and an empty tree: nothing banked or bought into either before.
	 *
	 * 8 SINCE 2026-11-18. A Solo Self-Found character holds its own gold (`Gold`, issue #2742): the owner ruled that day
	 * that such a character earns gold, and the design's Storage section puts its gold on the character, "its gold is
	 * its own". The upgrade step to version 8 (removed 2026-11-27) wrote a balance of 0 into a character written at 7: nothing dropped gold before.
	 *
	 * 7 SINCE 2026-11-02. The character carries its Cataclysm order seed (`CataclysmOrderSeed`, issue #1324 slice 6a), and
	 * The upgrade step to version 7 (removed 2026-11-27) wrote into a character written at 6 the seed its identifier gives (`CataclysmOrderSeedFor`): no
	 * character had one before the field existed, and that keeps an existing character to one fixed draw from then on.
	 *
	 * 6 SINCE 2026-11-02. The character carries the build its corrupted double is made from, captured at the crossing
	 * (`ConsumptionBuild`, issue #2688, the owner's decision O4), and the upgrade step to version 6 (removed 2026-11-27) wrote an empty build into a
	 * character written at 5: nothing captured one before the field existed.
	 *
	 * 5 SINCE 2026-11-02. The character carries its Consumption mark, issue #2688, and the upgrade step to version 5 (removed 2026-11-27) wrote "not
	 * marked" into a character written at 4: nothing could mark a character before the field existed.
	 *
	 * 4 SINCE 2026-11-01. The character carries its difficulty tier, issue #1472,
	 * and the upgrade step to version 4 (removed 2026-11-27) wrote tier 1 into a character written at 3, the tier
	 * the design starts every character at. A VERSION AND NOT A DEFAULT, ruled
	 * 2026-11-01: `game/Tests/SaveFixtures/README.md` lets a fixture gain a field
	 * without one only while nothing can load a save, and #753 made saves load.
	 *
	 * 3 SINCE 2026-09-24. A character may spend in only one class tree for each
	 * damage type, issue #2064, and a character written at 2 may hold points in
	 * two or three trees of one; the upgrade step to version 3 (removed 2026-11-27) kept one of them.
	 *
	 * 2 SINCE 2026-08-24, AND IT WAS 1. `SpentAttributePoints` below arrived
	 * when attribute allocation became something the running game produces, so
	 * a character written before that has no such field at all. Issue #50.
	 */
	static constexpr int32 SchemaVersionNow = 19;

	/**
	 * The Cataclysm order seed a character's identifier gives: what the upgrade step to version 7 (removed 2026-11-27) wrote into a character written
	 * before the field, and what the save writes for a character that never drew one. Issue #1324 slice 6a, ruled
	 * 2026-11-02.
	 *
	 * 32-BIT FNV-1a OVER THE IDENTIFIER'S SIXTEEN BYTES, IN THE ORDER ITS DIGITS ARE WRITTEN (`A`, `B`, `C`, `D`, each
	 * most significant byte first), THEN THE SIGN BIT CLEARED, so the seed is positive like every clock-drawn seed in the
	 * game. Written out here with its two constants (offset basis 2166136261, prime 16777619) and NOT `GetTypeHash`:
	 *
	 *   - STABLE ACROSS BUILDS. An engine upgrade may change `GetTypeHash(FGuid)`; this changes only if this function is
	 *     edited, and editing it would move every character's draw, which is why
	 *     `Cataclysm.CataclysmDraw.TheSeedAnIdentifierGivesIsFixed` pins three of its answers as numbers.
	 *   - STABLE ACROSS PLATFORMS. It reads the identifier's four whole numbers by shifting, never its bytes in memory,
	 *     so byte order cannot reach it; it is unsigned 32-bit arithmetic, which every compiler does alike.
	 *   - IT READS NOTHING BUT THE IDENTIFIER, so the writer gives a character the same seed whenever it asks.
	 *
	 * `tools/tests/test_a_character_keeps_its_cataclysm_draw.py` computes the same hash in Python for the committed
	 * fixtures' identifier and checks the figure the tests compare with.
	 */
	static int32 CataclysmOrderSeedFor(const FGuid& Identifier);

	virtual FName RecordType() const override { return TypeName; }
	virtual int32 CurrentSchemaVersion() const override { return SchemaVersionNow; }

	/** What names this character's own slot. Generated, never the player's
	 *  chosen name, so renaming is free and two characters may share a name. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FGuid CharacterId;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FString CharacterName;

	/**
	 * Lethality mode, population and the Solo Self-Found flag.
	 *
	 * ALL THREE ARE SET AT CREATION AND NONE EVER CHANGES, which is what lets
	 * them decide a storage layout. `UCataclysmSavePartition` turns this into the
	 * account record the character reads and writes, or into no account record at
	 * all when the character is Solo Self-Found.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmCharacterPartition Partition;

	/**
	 * The character's difficulty tier, 1 to 8. Issue #1472. `ACataclysmPlayerState::GetDifficultyTier`.
	 *
	 * VERSION 4 (ruled 2026-11-01, overriding the first ruling that it needed none): a record written before the field
	 * is at version 3 and the upgrade step to version 4 (removed 2026-11-27) wrote tier 1 into it, the tier the design starts every character at. The
	 * default here is the same 1, so a version 4 record somehow missing the key reads the same.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 DifficultyTier = 1;

	/**
	 * Whether the character is marked by crossing its tier's Consumption Threshold. Issue #2688.
	 * `ACataclysmPlayerState::IsMarkedByConsumption`. VERSION 5: a record written before the field is at version 4, and
	 * The upgrade step to version 5 (removed 2026-11-27) wrote false into it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bMarkedByConsumption = false;

	/**
	 * Whether this record was written since the Consumption Thresholds of 2026-12-30, which are about twice the ones before.
	 *
	 * A mark in a record without it may come from a limit that no longer stands, so the load takes that mark off when the
	 * worn residue is under the tier's limit of today (`FCataclysmSaveApply::CharacterInto`). EVERY SAVE WRITES TRUE, so it
	 * is done once: afterwards taking gear off and loading again clears nothing, and only killing the double does (the
	 * owner's rule O1). NO NEW VERSION: false, the default, is what a record written before the field means.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bMarkIsOfTheLimitsOf20261230 = false;

	/**
	 * The build the character had when it crossed the Consumption Threshold, which its corrupted double wears: the
	 * owner's decision of 2026-11-02 (O4), "the double is the character as it was at the crossing". Issue #2688.
	 * `ACataclysmPlayerState::ConsumptionBuild`. EMPTY (no worn items) for an unmarked character, and for a character
	 * marked before the field existed, whose double is then built from the gear worn when it arrives.
	 *
	 * VERSION 6: a record written before the field is at version 5, and the upgrade step to version 6 (removed 2026-11-27) wrote an empty build into it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmPlayerBuild ConsumptionBuild;

	/**
	 * The character's Cataclysm order seed: every run of this character faces the first N of
	 * `UCataclysmRoster::OrderFor(CataclysmOrderSeed)`, N its tier. Issue #1324 slice 6a.
	 * `ACataclysmPlayerState::GetCataclysmOrderSeed`. `docs/Cataclysm_GDD_v2.md`, Ending a Run: "The same tier means the
	 * same Cataclysms, by name and not only by count."
	 *
	 * VERSION 7: a record written before the field is at version 6, and the upgrade step to version 7 (removed 2026-11-27) wrote into it the seed its
	 * `CharacterId` gives (`CataclysmOrderSeedFor`). The default 0 is a seed like any other and not "none": a version 7
	 * record somehow missing the key reads as seed 0.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CataclysmOrderSeed = 0;

	/**
	 * A Solo Self-Found character's own gold. Issue #2742; `ACataclysmPlayerState::GetOwnGold`.
	 *
	 * THE DESIGN'S STORAGE SECTION: gold is held by the account once per lethality mode, and "A Solo Self-Found
	 * character is the exception again: its gold is its own and is shared with nothing". The owner ruled on 2026-11-18
	 * that such a character earns gold ("ssf characters can earn gold though"), reversing the coordinating session's
	 * G5, so its balance is here and every other character's is `UCataclysmAccountSave::Gold`. ZERO AND UNUSED FOR EVERY
	 * OTHER CHARACTER. `UCataclysmGameInstance::GoldHeldBy` is the one place that says which balance a character has.
	 *
	 * VERSION 8: a record written before the field is at version 7, and the upgrade step to version 8 (removed 2026-11-27) wrote a balance of 0 into it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 Gold = 0;

	/**
	 * A Solo Self-Found character's own gold debt, and the part of it taken each day: `UCataclysmAccountSave::GoldOwed`
	 * and `GoldOwedEachDay` for a character whose gold is its own. Issue #2741 slice 6e;
	 * `ACataclysmPlayerState::GetOwnGoldOwed`. ZERO AND UNUSED FOR EVERY OTHER CHARACTER. VERSION 11.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 GoldOwed = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 GoldOwedEachDay = 0;

	/**
	 * A Solo Self-Found character's own count of the tier 1 gold it has spent on city upgrades across runs:
	 * `UCataclysmAccountSave::GoldSpentOnCityUpgrades` for a character whose gold is its own. Issue #2741 slice 9;
	 * `ACataclysmPlayerState::GetOwnGoldSpentOnCityUpgrades`. ZERO AND UNUSED FOR EVERY OTHER CHARACTER. VERSION 14.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double GoldSpentOnCityUpgrades = 0.0;

	/**
	 * A Solo Self-Found character's own count of the tier 1 gold it has spent at the forge across runs:
	 * `UCataclysmAccountSave::GoldSpentAtTheForge` for a character whose gold is its own. #47 slice F6a;
	 * `ACataclysmPlayerState::GetOwnGoldSpentAtTheForge`. ZERO AND UNUSED FOR EVERY OTHER CHARACTER. VERSION 18.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double GoldSpentAtTheForge = 0.0;

	/**
	 * WHAT THE SOLO SELF-FOUND CHARACTER HAS LEARNED BY DISMANTLING: each affix row's known tier, 1 to 7, keyed by its row in
	 * `game/Data/Affixes.csv`; a row not named is not learned. Crafting slice 3, issue #2919: "Learning Recipes by
	 * Dismantling" in `docs/Cataclysm_GDD_v2.md`. `UCataclysmAccountSave::LearnedAffixTiers` for a character whose gold is its own; `ACataclysmPlayerState::GetOwnLearnedAffixTiers`. EMPTY AND UNUSED FOR EVERY OTHER CHARACTER.
	 *
	 * NO VERSION OF ITS OWN. A file written before it has no such field and reads as nothing learned, which is the owner's
	 * "Start empty" for old saves, so the record's version is not raised (`docs/Save_System_Design.md` section 5; the
	 * coordinating session, 2026-12-17).
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TMap<FName, int32> LearnedAffixTiers;

	/**
	 * THE ENCHANTMENTS THE SOLO SELF-FOUND CHARACTER HAS LEARNED BY DISMANTLING: each a benefit row of
	 * `game/Data/EnchantmentsPositive.csv`, sorted, each once. Crafting slice 4, issue #2919.
	 * `UCataclysmAccountSave::LearnedEnchantments` for a character whose gold is its own;
	 * `ACataclysmPlayerState::GetOwnLearnedEnchantments`. EMPTY AND UNUSED FOR EVERY OTHER CHARACTER.
	 *
	 * NO VERSION OF ITS OWN: a file written before it reads as nothing learned, the owner's "Start empty".
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FName> LearnedEnchantments;

	/**
	 * THE MERCHANT'S STOCK FOR THIS CHARACTER, and the tier it was rolled at (0: never rolled). Crafting slice 5.
	 * `ACataclysmPlayerState::GetMerchantStock`. Every character's, whatever its lethality mode.
	 *
	 * NO VERSION OF ITS OWN: a file written before it reads as tier 0, no stock yet, and the merchant rolls a first one
	 * when the screen opens (`UCataclysmMerchant::EnsureStock`), as for a new character.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmMerchantStockPiece> MerchantStock;

	/** See `MerchantStock`. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 MerchantStockTier = 0;

	/**
	 * THE SEED THE STOCK WAS ROLLED FROM, so a stock can be rolled again for a test or a reported bug:
	 * `UCataclysmMerchant::RollStock(MerchantStockTier, FRandomStream(MerchantStockSeed), ...)` gives the same pieces
	 * while the item tables are unchanged. 0 in a file written before it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 MerchantStockSeed = 0;

	/**
	 * THE CHARACTER'S RECENT SALES THE MERCHANT CAN SELL BACK, newest first, at most twelve. Crafting slice 5.
	 * `ACataclysmPlayerState::GetMerchantBuyBack`. Kept through a quit and a reload, emptied when a walk begins.
	 *
	 * NO VERSION OF ITS OWN: a file written before it reads as no recent sales.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmMerchantSale> MerchantBuyBack;

	/**
	 * When the save writer last wrote this record, in UTC, as ISO 8601 text; empty in a record written before the
	 * character select screen's second step. THE LAST WRITE OF THE CHARACTER RECORD, NEAR THE LAST PLAY BUT NOT EQUAL TO
	 * IT: the record is written on an inventory change and on a death, not on every moment of play. The select screen
	 * lists the newest first. Text and not a number of ticks, because JSON carries a number as a double, which cannot
	 * hold every tick. Issue #753, select-screen step 2, ruled 2026-10-31.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FString LastWrittenUtc;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 Level = 1;

	/**
	 * Experience toward the next level.
	 *
	 * 64 BITS RATHER THAN 32. This genre's later levels cost totals well past two
	 * billion, and a field that silently wraps is worse than one that is too
	 * wide. JSON carries it exactly: a number is a double, which holds every
	 * integer up to 2^53.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 Experience = 0;

	/**
	 * Every kill the character has made, in every run. Issue #1833, the kill
	 * counter. Written with the level, when this record is written: on an
	 * inventory change or a death, not on every kill.
	 *
	 * NOT A SCHEMA VERSION BUMP, for `UCataclysmRunSave::PartialDay`'s reason:
	 * a field with a sensible default. A record written before it reads nought.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LifetimeKills = 0;

	/**
	 * How the character's attribute points are spread across the eight.
	 *
	 * A CHARACTER HAS ONE POINT FOR EVERY LEVEL, so the total here can never
	 * exceed `Level` above. `ACataclysmPlayerState::SpendAttributePoints` is
	 * what enforces that; nothing revalidates it on load, which is the same
	 * trust every other field here is given.
	 *
	 * WHAT IS SAVED IS THE POINTS AND NOT WHAT THEY ARE WORTH. The eight gear
	 * affixes that increase an attribute are already saved as part of the gear
	 * that carries them, and `game/Data/Attributes.csv` says what a point does,
	 * so storing the resolved value would be storing the same thing twice and
	 * inviting the two to disagree. Issue #50.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmAttributePoints SpentAttributePoints;

	/**
	 * The attribute points that gear eaten by The Maw gave, for ever (2026-12-22). Apart from the points spent, because a reset
	 * of the attributes leaves them. NO NEW VERSION: a character written before it has eaten nothing, which is the default.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmAttributePoints EatenAttributePoints;

	/**
	 * The weapon type the player chose when the character was created.
	 *
	 * A WeaponType in `game/Data/ItemBases.csv`, such as `Greataxe`.
	 * `docs/Cataclysm_GDD_v2.md` section IV: it decides the character's initial
	 * skill set together with the damage type below. Issue #50.
	 *
	 * NOT A VERSION BUMP. `docs/Save_System_Design.md` section 5 says a field
	 * added later with a sensible default is not one, and the default here is
	 * `NAME_None`, which is what a record written before the creator existed
	 * reads back as and means "nobody chose".
	 *
	 * WHAT NOBODY CHOSE READS AS. `ACataclysmPlayerState::GetChosenWeaponType`
	 * answers `UCataclysmCharacterCreation::DefaultWeaponType` for an empty
	 * one, so an old save loads the character it always was.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FName StartingWeaponType;

	/**
	 * What the character looks like: sex, height, weight, muscle, face, hair, beard and colours. The owner, 2026-12-30: "Let's just
	 * do the sliders, give them a bunch of different hairstyles to pick from, skin tones, eye color, hair color."
	 *
	 * NOT A VERSION BUMP (`docs/Save_System_Design.md`, "What a version bump means in practice"): a record written before it reads
	 * the record's own default, the middle man of 180 cm, which is what `docs/DECISIONS.md` of that day says such a character is
	 * until its look is changed on the select screen. A VALUE NOBODY KNOWS IS NOT REFUSED: `ACataclysmPlayerState::SetLook` brings
	 * it into its limits (`FCataclysmCharacterLook::Allowed`).
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmCharacterLook Look;

	/**
	 * The damage type the player chose when the character was created.
	 *
	 * One of the eight. It decides which of the weapon's skills the character
	 * has, and which three class passive trees it can spend points in.
	 *
	 * IT IS NOT DERIVABLE FROM THE WEAPON WORN, which is why it is stored. A
	 * Greataxe can carry War, Demonic, Death or Chaos, and which of the four
	 * this character is has nothing to do with the axe.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FName StartingDamageType;

	/**
	 * Where this character's passive points are spent.
	 *
	 * ONE ENTRY PER NODE THAT HOLDS SOMETHING, keyed by the node's row name in
	 * `game/Data/PassiveNodes.csv` -- the tree and the node identifier together,
	 * because a node identifier is unique only within its tree.
	 *
	 * EVERY FIELD OF IT CARRIES `SaveGame` and that is not optional: the save
	 * writer walks only properties with that marker, so without it this
	 * serialises as an empty object and a character's whole tree is lost on
	 * every save with nothing reporting it. `FCataclysmAttributePoints` carries
	 * the same warning for the same reason.
	 *
	 * WHAT IS SAVED IS WHERE THE POINTS WENT, NOT WHAT THEY GRANT. Since
	 * 2026-08-25 a node can carry an authored effect, so there is now something
	 * resolved that could be stored -- and storing it would still be wrong, for
	 * the reason `SpentAttributePoints` gives above: `game/Data/PassiveEffects.csv`
	 * already says what a point in a node is worth, so saving the resolved value
	 * would store the same thing twice and invite the two to disagree.
	 * `UCataclysmPassiveTree::AccumulateInto` works it out again on load.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmPassiveAllocation PassiveAllocation;

	/**
	 * The unique Cataclysm bosses this character has defeated at least once.
	 *
	 * TEN PASSIVE POINTS EACH, ONCE. `docs/Cataclysm_GDD_v2.md` section XII
	 * says "Defeating a unique Cataclysm boss for the first time: 10 bonus
	 * passive points", and eight bosses at ten points is the 80 that takes the
	 * budget from 150 to 230.
	 *
	 * NAMES RATHER THAN A COUNT, because "first time" is a fact about which
	 * boss. A count could be raised eight times by beating one boss eight times.
	 *
	 * NOTHING FILLS IT YET. No unique Cataclysm boss exists in the game.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FName> DefeatedCataclysmBosses;

	/**
	 * `ACataclysmPlayerState::PassivePointsAnAllocationWasHandedWith`: the points of the allocation that the level
	 * and the bosses did not pay for when it was handed over. Issue #753, the character step.
	 *
	 * SAVED BECAUSE IT CANNOT BE WORKED OUT AGAIN. `SetPassiveAllocation` computes it from the level at the moment of
	 * the call, so a restore through that function would compute a different figure for a character that levelled up
	 * after its allocation was handed over. The 2026-10-09 "order a save loader must keep" entry in
	 * `docs/DECISIONS.md` says the loader has to add both this field and a way to restore it.
	 * `FCataclysmSaveApply::CharacterInto` puts it back through `ACataclysmPlayerState::RestorePassiveAllocation`.
	 * NOT A SCHEMA VERSION BUMP, for the reason the run record's `PartialDay` comment gives: a file written before
	 * this field existed reads it as 0, which is what such a character held unless it was handed an allocation.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 PassivePointsAnAllocationWasHandedWith = 0;

	/**
	 * The run this character is in the middle of: the `RunId` of the run record written beside it. Issue #753, the
	 * start-up step, ruled 2026-10-29: "Add the current run's identifier to the character record."
	 *
	 * WRITTEN BY `UCataclysmSaveWriter::WriteTheCharacterRecord` on every character write, from the run the writer is
	 * writing. READ BY `FCataclysmSaveLoad::CharacterAndRun`, which finds the run's slot through it. ALL ZEROS MEANS NO
	 * RUN, and a load then begins a new one. NOT A SCHEMA VERSION BUMP, for the reason the field above gives: a file
	 * written before it reads as all zeros, which is what such a character is treated as.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FGuid CurrentRunId;

	/**
	 * Cataclysmic Residue the character is carrying. A cost, never a benefit.
	 *
	 * NOTHING WRITES THIS FIELD, AND NOTHING NEEDS TO. Worn Residue is derived from the equipped items, each of which
	 * saves its own `FCataclysmItem::Residue` (`UCataclysmEquipmentComponent::WornResidue`, issue #1251). Kept rather than
	 * removed, ruled 2026-11-01: removing a saved field now needs a character record version, by the rule in
	 * `game/Tests/SaveFixtures/README.md`.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	float CataclysmicResidue = 0.0f;

	/**
	 * The carried gear: `UCataclysmInventoryComponent::GetSlots`, each piece with the cell of its corner. A record saved
	 * before 2026-12-31 holds 48 entries and no cells, and its pieces are laid out when it is loaded. Issue #880.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmCarriedSlot> CarriedSlots;

	/**
	 * The carried crafting materials, the materials tab: one entry per material, its `Material` and `Quantity` set.
	 * Version 16, issue #2849. `UCataclysmInventoryComponent::GetMaterialStacks` holds exactly this list.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmCarriedSlot> CarriedMaterials;

	/**
	 * The carried gems, the gems tab: one entry per gem and rarity, its `Gem`, `GemRarity` and `Quantity` set. Version
	 * 15, issue #2849. `UCataclysmInventoryComponent::GetGemStacks` holds exactly this list.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmCarriedSlot> CarriedGems;

	/**
	 * What the character is wearing: one entry per occupied slot, each naming
	 * its slot. See `FCataclysmWornItem` for why by name. Since 2026-09-24.
	 *
	 * AN EMPTY LIST IS THE DEFAULT, AND IT IS NOT A VERSION BUMP: a file written
	 * before this field existed reads as a character wearing nothing, which is
	 * section 5's "field added with a sensible default".
	 *
	 * `FCataclysmSaveApply::CharacterInto` restores it, through
	 * `UCataclysmEquipmentComponent::RestoreWornGear` (#753).
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmWornItem> WornGear;

	/**
	 * A Solo Self-Found character's own empire upgrade points, banked and not yet spent.
	 *
	 * SEPARATE FROM THE ACCOUNT RECORD'S, and not a copy of it. A Solo Self-Found
	 * character shares an empire tree with no other character at all, not even
	 * another Solo Self-Found one, so its points cannot live in a record that
	 * anybody else reads. Left at zero and unused for every other character.
	 *
	 * A DOUBLE SINCE VERSION 9, AND BANKED INTO SINCE THEN (issue #2741 slice 1c): a defeated dungeon's award banks here
	 * for such a character (`UCataclysmGameInstance::BankEmpirePointsFor`), a fraction kept as the account's is, and its
	 * own tree spends it. It was an `int32` nothing wrote until then. `ACataclysmPlayerState::GetOwnEmpireUpgradePoints`
	 * holds it in play.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double PrivateEmpireUpgradePoints = 0.0;

	/**
	 * What a Solo Self-Found character's own empire upgrade tree has bought, in the account record's shape
	 * (`UCataclysmAccountSave::EmpireTree`). Empty and unused for every other character. Issue #2741 slice 1c, VERSION 9;
	 * `ACataclysmPlayerState::GetOwnEmpireTree` holds it in play, and `UCataclysmGameInstance::EmpireTreeHeldBy` is the one
	 * place that says which tree a character has.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmPassiveAllocation PrivateEmpireTree;

	/**
	 * How many respecs of a Solo Self-Found character's own tree are free, as `UCataclysmAccountSave::
	 * FreeEmpireTreeRespecs` is for a partition's. The owner's yes of 2026-12-30. Unused for every other character.
	 *
	 * 1 IN A FILE THAT DOES NOT HOLD IT, which is every character saved before 2026-12-30, so the record stays at
	 * version 19. A NEW CHARACTER HAS NONE: its player state begins at 0 (`ACataclysmPlayerState::
	 * GetOwnFreeEmpireTreeRespecs`), and the gatherer writes what the state holds.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 PrivateFreeEmpireTreeRespecs = 1;

	/** Which making of the nodes the character's own tree was saved with, as `UCataclysmAccountSave::EmpireTreeNodesMade` is for
	 *  a partition's. 1 in every character saved before 2027-01-01, so the record stays at version 19. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 PrivateEmpireTreeNodesMade = 1;

	/**
	 * A Solo Self-Found character's own 600-slot stash, for the same reason.
	 *
	 * THIS IS WHY A SOLO SELF-FOUND RECORD IS ABOUT TEN TIMES THE SIZE of an
	 * ordinary one, which section 3 tells implementers to expect. Empty for every
	 * other character.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmCarriedSlot> PrivateStash;

	/**
	 * Which pool skill the player chose for which key: `ACataclysmPlayerState::GetSkillAssignment`. Issue #837 layer 3.
	 *
	 * BY ROW AND BY SLOT NAME, so neither the table's order nor the enum's moves a choice; a choice whose weapon is off
	 * is kept here as it is kept in play (Q5).
	 *
	 * ONE FIELD AND NO VERSION BUMP, ruled 2026-10-25 (Q6): an empty list is the default and means no choice, the
	 * default fill, so a file written before it reads as the character it always was (section 5 of
	 * `docs/Save_System_Design.md`). `FCataclysmSaveApply::CharacterInto` puts it back AS DATA, before the restore's one
	 * fill (`ACataclysmPlayerState::RestoreSkillChoices`, issue #837 slice 1); until then it went through `AssignSkill`
	 * after the fill, which dropped a choice whose weapon was off.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmSkillChoice> SkillAssignment;

	/**
	 * What each key held by default after the last fill: `ACataclysmPlayerState::GetRememberedDefaults`. Issue #837
	 * slice 1, the owner's Q1 of 2026-11-24 ("the keys stay as they are"). Put back with the choices, as data, before the
	 * restore's one fill, so a loaded character's keys are the keys it was saved with.
	 *
	 * VERSION 17 (the upgrade step to version 17 (removed 2026-11-27) wrote an empty list): from issue #1472 on, a field added to a record takes a
	 * version (`game/Tests/SaveFixtures/README.md`). Empty is what a character written before it holds: its first fill
	 * after loading remembers the default it showed before.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmSkillChoice> RememberedDefaults;

	/**
	 * Which held weapon type gives the basic attack: `ACataclysmPlayerState::GetBasicAttackWeaponType`, None for no
	 * choice. The skills page item of 2026-12-03, VERSION 19. A TYPE, so it means the same weapon in either hand, and
	 * kept when that weapon is off, as a skill choice is. Put back as data before the restore's one fill.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FName BasicAttackWeaponType;

	/**
	 * Each skill's total experience, by skill row: `ACataclysmPlayerState::GetSkillExperienceRecord`. Issue #2764,
	 * version 10. THE TOTAL AND NOT THE LEVEL, because the level is the experience read against the character's level
	 * (`UCataclysmSkillLevels::LevelFor`), and a level saved beside it could disagree with both. A skill whose weapon is
	 * off keeps its entry, as its choice is kept, for when the weapon returns. One entry per row, in no set order.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmSkillExperience> SkillExperience;
};

/**
 * The run record: the state of one run, discarded when the run ends.
 *
 * SHARED BY THE PARTY. Section 1: the death penalty "is paid once for the party,
 * not once per player" and is charged against the shared empire clock, so the
 * day count, the empire and the dungeon timers belong to the run rather than to
 * any one character.
 *
 * IT IS THE RECORD THAT CHANGES CONSTANTLY, and that is why the format has three
 * records rather than one. Section 6: the run is written on the frequent
 * cadence, the account record only when it actually changes, and it is that
 * split which makes a constant save affordable.
 *
 * THIS COMMENT USED TO LIST FOUR THINGS AS DELIBERATELY ABSENT and by
 * 2026-09-06 it was wrong about all four. It said the empire graph, the active
 * dungeons with their resolve timers, the surge schedule and Cataclysm quest
 * progress all lived in the `CataclysmEmpire` module's design and that "none of
 * them has a runtime shape yet". The first three are FIELDS OF THIS CLASS --
 * `Cities`, `Dungeons` with `DungeonTimers`, and the five surge fields -- put
 * there by the slices of issue #1307. The fourth gained a runtime shape on
 * 2026-09-06: `UCataclysmEmpireRun::QuestObjectives`, issue #1324 slice 5.
 *
 * A DUNGEON'S MODIFIERS ARE HERE NOW and used not to be. This list said "the
 * 117 rows of `game/Data/DungeonModifiers.csv` are not on `FCataclysmDungeon`
 * at all yet, so there is nothing to write" until issue #41's modifier slice put
 * `Modifiers` and `ModifierScore` on that struct. Both are `SaveGame`, so both
 * are written by `Dungeons` below without a field of their own here.
 *
 * WHAT IS STILL ABSENT, and this is the corrected list:
 *
 *   - **What the player has achieved this run IS HERE NOW**, since issue
 *     [#1374](https://github.com/sdubois777/Cataclysm/issues/1374): the
 *     fourteen fields under "Progress" below, since version 3 the five
 *     last-death fields after them, and since version 4 the three Cataclysm
 *     boss dungeon fields after those.
 *     `FCataclysmSaveApply::RunInto` puts them back into a run, and nothing in the game calls it yet ([#753](https://github.com/sdubois777/Cataclysm/issues/753)).
 *   - **What tier the run is played at, and which Cataclysms it faces, ARE
 *     HERE NOW**, since issue
 *     [#1471](https://github.com/sdubois777/Cataclysm/issues/1471): the two
 *     fields under "Identity" below. `FCataclysmSaveApply::RunInto` puts them back into a run, and nothing in the game calls it yet (#753).
 *   - **The last surge's day, two stream positions and the Corrupted Stalker's
 *     seed ARE HERE NOW**, since #753's first step: the four "Restore" fields.
 *
 * `FCataclysmSavedFloor` IS here, in full, because section 6 specifies its
 * contents exactly and it is the requirement the whole feature exists for.
 */
UCLASS(BlueprintType)
class CATACLYSM_API UCataclysmRunSave : public UCataclysmSaveRecord
{
	GENERATED_BODY()

public:
	static const FName TypeName;

	/**
	 * 2 SINCE 2026-11-02. The run carries the corrupted double's hunt (issue #2688): three fields on `Walk` and three on
	 * `Floor.RuleState`, and the upgrade step to version 2 (removed 2026-11-27) wrote their defaults into a run written at 1, where no double could
	 * hunt. A VERSION AND NOT A DEFAULT, by `game/Tests/SaveFixtures/README.md`: saves load since #753, so a field added
	 * to a record takes a version (ruled 2026-11-02). Until then it was 1, and the comments below that say a field
	 * needed no bump were written while nothing loaded a save.
	 *
	 * 3 SINCE 2026-11-02 AS WELL. The run keeps what the player's last death cost (issue #41): five fields beside the
	 * last hit's, `LastDeathDay` to `LastDeathFallenCityIds`, and the upgrade step to version 3 (removed 2026-11-27) wrote an empty death into a run
	 * written at 2.
	 *
	 * 4 SINCE 2026-11-02. The run keeps its Cataclysm boss dungeon (issue #1324 slice 6b): whether it has opened, the
	 * day it opened and the floors it rolled, `bCataclysmDungeonOpened` to `CataclysmDungeonBaseFloors`, and
	 * The upgrade step to version 4 (removed 2026-11-27) wrote a boss not yet opened into a run written at 3.
	 *
	 * 5 SINCE 2026-11-03. The run carries the win of the run before it (issue #1324 slice 6e): the day, the tier, the
	 * Cataclysm and the passive points, `LastRunWonDay` to `LastRunWonPassivePoints`, and the upgrade step to version 5 (removed 2026-11-27) wrote "the
	 * run before this one was not won" into a run written at 4.
	 *
	 * 6 SINCE 2026-11-17. A trip between the capital and a dungeon is a save and a load (issue #2733 slice 3), so the run
	 * carries what the map a walk's end returns to shows: the last defeat's empire points, `LastEmpirePointsAwarded`
	 * (ruled Q3), the last clear, `LastClearDay` to `LastClearWalkDays`, and what the last walk's days did,
	 * `LastDaysAway` (both ruled Q6). The upgrade step to version 6 (removed 2026-11-27) wrote "no award, no clear, no walk ended" into a run written at 5.
	 *
	 * 7 SINCE 2026-11-18. A gold pile can lie on the floor (issue #2742), so a ground item carries `Gold`, and
	 * The upgrade step to version 7 (removed 2026-11-27) wrote a `Gold` of 0 on every ground item of a run written at 6: no kill dropped gold before.
	 *
	 * 8 SINCE 2026-11-18. The run carries its mask on every dungeon's walk seed, `WalkSeedMask` (issue #2749, B10), so
	 * two runs' dungeons differ, and the upgrade step to version 8 (removed 2026-11-27) wrote a mask of 0 into a run written at 7: the mask that gives
	 * every dungeon the seed it had then, so that run's floors, Edicts and Corrupted Stalker roll stay as they were.
	 *
	 * 9 SINCE 2026-11-19. The run carries what the empire upgrade tree's event rules count (issue #2741 slice 3b): the
	 * clears since the last surge, the cities reclaimed and whether the Last Stand has held, `ClearsSinceLastSurge` to
	 * `bSanctuaryLastStandSpent`; and each city upgrade carries the day it was bought, `BoughtDay`. The upgrade step to version 9 (removed 2026-11-27)
	 * writes 0, 0, false and a `BoughtDay` of 0 on every upgrade into a run written at 8: nothing counted, and every
	 * upgrade held since the run began.
	 *
	 * 10 SINCE 2026-11-19. A saved creature says whether it is a Vengeful Wraith, `bIsVengefulWraith` (issue #2725),
	 * and the upgrade step to version 10 (removed 2026-11-27) wrote false on every saved creature of a run written at 9: nothing in it tells a wraith
	 * from another risen creature. THE RUN RECORD'S 10, not the character record's, which reached its own 10 on the
	 * same day for skill levels (issue #2764); the two numbers are each record's own.
	 *
	 * 11 SINCE 2026-11-20. The run carries the dungeons cleared since the character last died, `ClearsSinceLastDeath`
	 * (issue #2741 slice 5b, Relentless Pursuit), and the upgrade step to version 11 (removed 2026-11-27) wrote into a run written at 10 the run's own
	 * `DungeonsCleared` when it records no death (an empty `LastDeathDungeonName`), every clear having been made
	 * without dying, and 0 when it records one, because the clears after it cannot be told from the clears before.
	 *
	 * 12 SINCE 2026-11-20. Issue #2741 slice 6b: each city carries whether a dungeon has damaged it this run,
	 * `bTookSurgeDamage` (Price Controls); the run carries whether its population has fallen below half since a city
	 * was last reclaimed, `bPopulationFellBelowHalf` (Stimulus Package); and the walk carries the gold dropped and
	 * picked up in it, `GoldDroppedThisWalk` and `GoldPickedUpThisWalk` (Cleanup Crew). The upgrade step to version 12 (removed 2026-11-27) wrote false
	 * on every city, false on the run and 0 and 0 on the walk: the record cannot prove a city's past damage (a city
	 * below its maximum may be one whose maximum the tree raised), the effective maximum the run's flag compares against
	 * depends on the tree, which the record does not hold, and a walk resumed from it counts its gold from the load.
	 *
	 * 13 FROM 2026-11-21. Issue #2825: a city upgrade takes days to build, so each city carries what it is building,
	 * `Building`, and each upgrade the days left on it, `BuildDaysLeft`. The upgrade step to version 13 (removed 2026-11-27) wrote an empty `Building`
	 * on every city and a `BuildDaysLeft` of 0 on every upgrade it holds: a version 12 run could build nothing, since
	 * every purchase was finished at once.
	 *
	 * 15 SINCE 2026-11-22. Issue #2741 slice 9: Economic Bailout's once a run on each city (`FCataclysmCity::bBailedOut`),
	 * Scout Parties' bonus dungeons (`FCataclysmDungeon::bBonus`, `BonusDungeonsCleared`) and Bribery's once a surge
	 * (`bBribedThisSurge`). The upgrade step to version 15 (removed 2026-11-27) wrote each false or 0: a version 14 run could use none of slice 9's nodes.
	 *
	 * 16 SINCE 2026-11-22. Issue #2838: whether the cleanse city upgrade has been bought in the run,
	 * `bCleanseBoughtThisRun`, once a run. The upgrade step to version 16 (removed 2026-11-27) wrote false: a version 15 run could not buy it, because
	 * it was refused as not built.
	 *
	 * 17 SINCE 2026-11-22. Issue #2840: a thrall's saved creature keeps the skill that took it and that skill's level
	 * factor at the take (`FCataclysmSavedCreature::TakenBySkillRow`, `TakenLevelFactorOnCreatures`). The upgrade step to version 17 (removed 2026-11-27)
	 * writes, on a creature the player commanded, Subjugate's row (`Demonic_Staff_Ultimate`, the one row of
	 * `WeaponSkills.csv` that takes a creature) and 1, the factor at level 1, since the level at the take was not
	 * recorded; and None and 1 on every other creature. Ruled by the coordinating session on 2026-11-22 (Q1).
	 *
	 * 18 SINCE 2026-11-24. An item records the gear level and the difficulty tier it arrived at
	 * (`FCataclysmItem::GearLevelAtDrop`, `TierAtDrop`, issue #2848 slice S2). The upgrade step to version 18 (removed 2026-11-27) wrote -1 and 0,
	 * "not known", on every ground item: nothing recorded it before. A version and not a default, ruled by the
	 * coordinating session on 2026-11-24, as the character record's 15.
	 *
	 * 19 SINCE 2026-11-24. A Rift's altars that have fallen on the floor being fought on
	 * (`FCataclysmSavedFloorRuleState::RiftAltarsDestroyed`, issue #51 slice B1), so a load does not stand them up
	 * again. The upgrade step to version 19 (removed 2026-11-27) wrote an empty list into the floor's rule state: no altar stood in any dungeon before.
	 *
	 * 14 FROM 2026-11-22. Issue #46, slices G3 and G5: an item's `Sockets` is a list of typed sockets where it was a
	 * count, and a ground item may be a stack of gems (`Gem`, `GemRarity`, `GemQuantity`). The upgrade step to version 14 (removed 2026-11-27) wrote
	 * each saved count of N as N empty sockets that fit any type, as the coordinating session ruled on 2026-11-21, and
	 * no gem on every ground item: no kill dropped a gem before.
	 *
	 * 20 SINCE 2026-11-25. Issue #2864 (written as 18 on 2026-11-24 and renumbered when it was rebuilt on development), the owner's redesign of Abyssal Rifts: a floor holds several rifts the player
	 * can kill, so the floor's rule state carries each rift's health left and seconds stood
	 * (`FCataclysmSavedFloorRuleState::AbyssalRiftHealthLeft`, `AbyssalRiftSecondsAlive`) where it carried one rift's
	 * state (`AbyssalRiftState`). The upgrade step to version 20 (removed 2026-11-27) removed the state and writes, for a state other than 0 -- a rift
	 * the player had met, which loaded closed and failed -- every rift a floor can hold as killed, and for 0 nothing.
	 *
	 * 21 SINCE 2026-11-25. Issue #51 slice B4, the War quest: a Siege's growth counts the days on the city it stands on
	 * now, so each dungeon carries the day it reached that city (`FCataclysmDungeon::ArrivedDay`, `INDEX_NONE` until
	 * it first moves), and each city the Cataclysm whose hit felled it (`FCataclysmCity::FellTo`), which decides
	 * whether a fall was to War. The upgrade step to version 21 (removed 2026-11-27) wrote `INDEX_NONE` into every dungeon -- growth then counts from
	 * `SpawnedDay`, as it did -- and `None` into every city: what felled a city before was not recorded.
	 *
	 * 22 SINCE 2026-11-25. Issue #51 slice B5, the Death quest: an Abomination lair's boss grows with the cities fallen
	 * when the lair appeared, so each dungeon carries that count (`FCataclysmDungeon::CitiesFallenBefore`, 0 for a
	 * dungeon that is not a lair). The upgrade step to version 22 (removed 2026-11-27) wrote 0 into every dungeon: no version 21 run recorded it, and a
	 * lair loaded from one has an Abomination of the base strength.
	 *
	 * 23 SINCE 2026-12-03. Issue #3071: a saved creature says whether it is a Demon Prince and whether it is a Vampire
	 * Lord (`FCataclysmSavedCreature::bIsADemonPrince`, `bIsAVampireLord`). No upgrade step, by the owner's ruling of
	 * 2026-11-27 ("Remove; old saves reset"): a version 22 run is refused.
	 */
	static constexpr int32 SchemaVersionNow = 23;

	virtual FName RecordType() const override { return TypeName; }
	virtual int32 CurrentSchemaVersion() const override { return SchemaVersionNow; }

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FGuid RunId;

	/**
	 * The current day of the run.
	 *
	 * A WHOLE NUMBER, AND NOT THE WHOLE CLOCK. It used to say it was, on the
	 * grounds that one floor cost exactly one day so the day count and the
	 * progress count were the same number. That is no longer true: a floor costs
	 * one day only as a starting rate, and once a city upgrade or the empire
	 * tree has shortened a walk some floors cost none. From issue #1266 until
	 * 2026-12-21 a floor could cost part of a day, and `PartialDay` below held it.
	 *
	 * WRITTEN FROM `UCataclysmEmpireRun::Day` by
	 * `UCataclysmSaveWriter::WriteTheRunRecord`, and only when there is a run to
	 * read. A save written with no empire run going leaves whatever was here
	 * alone rather than writing a zero, so a record loaded from disk and then
	 * refreshed does not lose the day it already held.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 Day = 0;

	/**
	 * Time spent that has not yet added up to a whole day, from
	 * `UCataclysmDayClock::PartialDay`. Always at least 0 and below 1.
	 *
	 * NOTHING THE GAME CHARGES ADDS TO IT SINCE 2026-12-21, the owner's rule that
	 * a day is "either a day or it isn't": every floor is charged whole days
	 * (`UCataclysmEmpireRun::WalkDaysForFloor`), so a run begun since then holds
	 * 0 here. Before issue #1266 every floor was charged a whole day and this was 0 too.
	 * Between the two a shortened walk charged each floor the same part of a day,
	 * and a run saved in that time can hold one. It is kept as it was and never
	 * becomes a day, because only whole days are added to it.
	 *
	 * ZERO IS THE HONEST DEFAULT, and it is what a save written before this
	 * field existed reads back as -- which is also what it meant at the time, for
	 * the reason above. **Adding a field with a sensible default is not a schema
	 * version bump**: `docs/Save_System_Design.md` section 5 says so, because a
	 * `UPROPERTY(SaveGame)` field missing from a file simply keeps its default.
	 * So `SchemaVersionNow` did not move for it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	float PartialDay = 0.0f;

	/**
	 * The whole days a walk under way has spent and the empire has not yet run, `UCataclysmEmpireRun::OwedDays`.
	 * Since 2026-10-24 a walk's days run when the player leaves the dungeon, so a run saved mid-walk carries them
	 * here. Zero outside a walk, and what a file written before this field existed reads back as.
	 *
	 * NOT A SCHEMA VERSION BUMP, for `PartialDay`'s reason above.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 DaysOwed = 0;

	/**
	 * The empire's 25 cities, as they stood.
	 *
	 * ONLY THE MUTABLE HALF OF EACH ONE IS IN HERE, because only fields marked
	 * `SaveGame` are written and `FCataclysmCity` marks exactly the ones a run
	 * can change. Its name, tier, position and its three adjacency lists are not
	 * saved: `UCataclysmEmpireMap::Build` recomputes all of them identically, so
	 * restoring is a rebuild and then an overlay. See that struct for the split.
	 *
	 * EMPTY MEANS NO EMPIRE WAS SAVED, not an empire of no cities. A save
	 * written with no campaign running leaves this alone rather than emptying
	 * it, the same rule `Day` follows.
	 *
	 * WHAT ELSE A RESTORED EMPIRE NEEDS IS HERE TOO, in the fields below: the
	 * dungeons standing on the map with their resolve timers, and the surge
	 * schedule with the position the run's random stream had reached. All three
	 * were separate slices of issue
	 * [#1307](https://github.com/sdubois777/Cataclysm/issues/1307) because each
	 * carried a different trap.
	 *
	 * AND NOTHING READS ANY OF IT BACK YET. Nothing in the running game loads a
	 * save at all -- issue #753 -- so this is what a restore will need rather
	 * than something a player can already feel.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmCity> Cities;

	/**
	 * How many upgrade slots each city has. Three, or two on Heretic.
	 *
	 * SAVED BESIDE THE CITIES BECAUSE IT GOVERNS THEM, and because the thing it
	 * is derived from -- the run's lethality mode -- lives on the surge
	 * scheduler, which is a later slice. Restoring the cities without it would
	 * let a Heretic empire buy a third upgrade.
	 *
	 * ZERO MEANS NOTHING WROTE IT, which is what a save from before this field
	 * existed reads back as, and a restore should take the ordinary three rather
	 * than none.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CityUpgradeSlots = 0;

	/**
	 * The dungeons standing on the map.
	 *
	 * THE ONE THING IN A SAVED EMPIRE WITH NO HARD CEILING. Everything else has
	 * one: 25 cities, at most three upgrades each. This list shrinks when the
	 * player clears a dungeon, when a city falls and absorbs what stood on it,
	 * and, since 2026-10-13, when an ordinary dungeon hits its city and leaves.
	 *
	 * THE FIGURES BELOW WERE MEASURED BEFORE 2026-10-13, with a resolved
	 * dungeon staying on the map and surges of 4 every 120 days. They were not
	 * measured again. With ordinary dungeons leaving, fewer should stand at
	 * once; that is a reading and not a measurement.
	 *
	 * WHAT IT ACTUALLY REACHES, measured over 200 campaigns each in the model
	 * this layer is a port of: about 13 standing at once in ordinary play,
	 * 45 at the worst; about 117 under the harshest settings the design allows,
	 * 140 at the worst. At 12 fields a dungeon and 5 a timer that is a few
	 * thousand numbers, which is not a size worth designing around.
	 *
	 * IT IS WRITTEN WITH `DungeonTimers` OR NOT AT ALL. See there.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmDungeon> Dungeons;

	/**
	 * One resolve timer for each of those dungeons.
	 *
	 * A SEPARATE LIST BECAUSE THE GAME KEEPS IT SEPARATE. The day clock holds a
	 * timer for each standing dungeon and nothing else about it, and the two are
	 * kept in step by `UCataclysmEmpireRun` and by nothing else.
	 *
	 * NEITHER LIST IS EVER WRITTEN WITHOUT THE OTHER AGREEING WITH IT. A save
	 * refuses rather than writing a pair that disagrees, so a file can never
	 * hold a dungeon with no timer -- which would sit on its city for ever --
	 * or a timer with no dungeon, which would bite a city on behalf of nothing.
	 * `UCataclysmEmpireRun::DungeonsAgreeWithTimers` is the one definition of
	 * agreement, and the restore will call the same one.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmDungeonTimer> DungeonTimers;

	/**
	 * Which dungeon the player was standing in, or -1.
	 *
	 * ITS TIMER IS THE ONE THAT DOES NOT MOVE, so a restore that forgot this
	 * would start counting down the dungeon the player is inside.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CurrentDungeonId = -1;

	/**
	 * When the next wave of dungeons is due, and how the schedule has escalated.
	 *
	 * FIVE PLAIN NUMBERS, WRITTEN OUT RATHER THAN COPIED FROM THE SCHEDULER. The
	 * surge scheduler is an object rather than a struct, so there is nothing to
	 * embed; and writing the fields out means the record says what it holds
	 * instead of inheriting whatever that class gains later.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	ECataclysmSurgeMode SurgeMode = ECataclysmSurgeMode::Static;

	/** 0 Standard, 1 Hardcore, 2 Heretic. It changes how many dungeons a wave
	 *  brings and how many upgrade slots a city has. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 SurgeLethalityRung = 0;

	/** How many surges have already fired, which is what escalation counts. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 SurgeIndex = 0;

	/** How many have fired in total, including those a city falling caused. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 SurgesFired = 0;

	/** Which day the next wave is due on. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	float NextSurgeDay = 0.0f;

	/**
	 * Where the run's main source of chance, `UCataclysmEmpireRun::Stream`, had got to.
	 *
	 * NOT ITS ONLY ONE. The run draws from two more streams and one more seed, all made from the seed it began with,
	 * which nothing keeps: the four "Restore" fields at the end of this class hold them, since issue #753.
	 *
	 * **THIS FIELD EXISTS BECAUSE `FRandomStream` IS HALF SAVABLE, WHICH IS
	 * WORSE THAN NOT SAVABLE AT ALL.** The engine's reflected declaration in
	 * `NoExportTypes.h` marks its `InitialSeed` with `SaveGame` and its `Seed` --
	 * the position reached in the sequence -- without it. So embedding the
	 * stream would write the seed the run STARTED from, restore to the beginning
	 * of the sequence, and replay every surge already generated, while looking
	 * like it had worked.
	 *
	 * SO THE POSITION IS WRITTEN EXPLICITLY, from `GetCurrentSeed`, and a
	 * restore calls `Initialize` with it. That continues the sequence exactly.
	 * It does not restore `InitialSeed`, which nothing in this project reads --
	 * `GetInitialSeed` appears nowhere in `game/Source/` -- and which there is no
	 * public way to set independently.
	 *
	 * **DO NOT "SIMPLIFY" THIS BY MARKING `UCataclysmEmpireRun::Stream` AS
	 * `SaveGame`.** It would compile, write a plausible-looking number, and
	 * silently give a restored run a different future from the one it was saved
	 * with. `Cataclysm.SaveWriter.ASavedScheduleRollsTheSameNextWave` compares
	 * the next WAVE rather than the seed, and is what would notice.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 RandomStreamSeed = 0;

	/**
	 * The kills made this run by the character playing it. Issue #1833, the
	 * kill counter. One count: solo play. Co-operative play would need one per
	 * character, beside `Characters`.
	 *
	 * NOT A SCHEMA VERSION BUMP, for `PartialDay`'s reason above.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 RunKills = 0;

	/** The character records taking part: one in solo play, up to four in
	 *  co-operative play. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FGuid> Characters;

	/** The floor being fought on, as it stands. Empty when nobody is in a
	 *  dungeon. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmSavedFloor Floor;

	/** What the dungeon being walked has built up across its floors; see `FCataclysmSavedWalk`. Issue #753. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmSavedWalk Walk;

	// ---- PROGRESS: what the player has achieved this run. Issue #1374. ----
	//
	// EACH IS `UCataclysmEmpireRun`'s FIELD OF THE SAME NAME, copied by
	// `FCataclysmSaveGather::ProgressFrom`; read the meaning there. NOT A SCHEMA
	// VERSION BUMP, for `PartialDay`'s reason above: a file written before these
	// existed keeps each default, which is what such a file meant.
	// `FCataclysmSaveApply::RunInto` puts them back; nothing in the game calls it yet (#753).

	/** Quest objectives earned: the win condition's counter. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 QuestObjectives = 0;

	/** The same, for each active Cataclysm, which is what the unlock rule reads. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TMap<ECataclysmType, int32> QuestObjectivesByCataclysm;

	/** Ordinary dungeons cleared: the Cataclysm boss dungeon's earned depth. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 BasicDungeonsCleared = 0;

	/** Every dungeon cleared. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 DungeonsCleared = 0;

	/** How many times a dungeon's timer ran out and the empire paid. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 DungeonsDetonated = 0;

	/** How many times a Quest dungeon's timer hit its host city. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 QuestHits = 0;

	/** Of the surges fired, how many fired because the board was empty. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 SurgesFromEmptyBoard = 0;

	/**
	 * The next dungeon number the run will hand out. It only counts up, and a
	 * restore that began it again at nought would give new dungeons the numbers
	 * of the ones it had just put back.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 NextDungeonId = 0;

	/** The empire screen's last-hit line: its day, its city, and whether a Quest timer made it. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastHitDay = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastHitCityId = INDEX_NONE;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bLastHitWasAQuestTimer = false;

	/** The empire screen's last-move line: its day, and the cities a fall moved a Quest dungeon from and to. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastMoveDay = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastMoveFromCityId = INDEX_NONE;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastMoveToCityId = INDEX_NONE;

	/**
	 * The empire screen's last-death line: the day, the dungeon's name, the walk's days, the death's own days, and
	 * the cities its resolve felled. `UCataclysmEmpireRun::LastDeathDay` and the four beside it; issue #41, ruled
	 * 2026-11-02. SAVED BECAUSE THE LAST HIT IS, and so A SCHEMA VERSION, 3: the upgrade step to version 3 (removed 2026-11-27) wrote an empty death
	 * into a run written at 2, where none was kept.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastDeathDay = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FString LastDeathDungeonName;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastDeathWalkDays = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastDeathDaysCost = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<int32> LastDeathFallenCityIds;

	/** `UCataclysmEmpireRun::LastDeathCityTook`, since 2026-12-23. No version was raised: a file without it loads as empty,
	 *  and the line then says that no city fell, as it did. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FString LastDeathCityTook;

	/**
	 * The run's Cataclysm boss dungeon: whether it has opened, the day it opened, and the floors it rolled before any
	 * ordinary dungeon's floor was added. `UCataclysmEmpireRun::bCataclysmDungeonOpened` and the two beside it; issue
	 * #1324 slice 6b, 2026-11-02. A SCHEMA VERSION, 4: the upgrade step to version 4 (removed 2026-11-27) wrote a boss not yet opened -- false, 0 and 0
	 * -- into a run written at 3, which is what such a run was, since nothing opened one before.
	 *
	 * THE DEPTH IS NOT SAVED HERE, because it is worked out: the floors rolled plus `BasicDungeonsCleared`, which is
	 * saved above. The dungeon itself, while it stands, is in `Dungeons` with its floors like any other, on no city.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bCataclysmDungeonOpened = false;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CataclysmDungeonOpenedDay = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CataclysmDungeonBaseFloors = 0;

	/**
	 * `UCataclysmEmpireRun::CataclysmContributions`: every ordinary dungeon defeated this run, with its sender and
	 * sub-type. Issue #3037, slice S2.
	 *
	 * NO VERSION WAS RAISED FOR IT, by the save rule of 2026-12-04 (`docs/Save_System_Design.md`, "What a version
	 * bump means in practice"): a file without it is converted on load, in `FCataclysmSaveApply::RunInto`, into one
	 * contribution with no sender and no sub-type for each of its `BasicDungeonsCleared`, which the fight spreads
	 * evenly over every arena. `Cataclysm.EarnedBossSave.AnOldShapeBossAndNoContributionsLoadAsTheNewShape` holds it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<FCataclysmContribution> CataclysmContributions;

	/**
	 * `UCataclysmEmpireRun::ContributionsTakenByQuests`, so the conversion above counts those as named. No version was
	 * raised: a file without it was written before any were taken, and loads as 0.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 ContributionsTakenByQuests = 0;

	/** `UCataclysmEmpireRun::ContributionsOwedToQuests`. No version was raised: a file without it loads as empty. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TMap<ECataclysmType, int32> ContributionsOwedToQuests;

	/**
	 * The run before this one, when it was won: the day it was won, the tier it was played at, the Cataclysm whose boss
	 * the win was paid for, and the passive points that paid. `UCataclysmEmpireRun::LastRunWonDay` and the three beside
	 * it; issue #1324 slice 6e, 2026-11-03. A SCHEMA VERSION, 5: the upgrade step to version 5 (removed 2026-11-27) wrote "not won" -- 0, 0, `None` and
	 * 0 -- into a run written at 4, which is what such a run carried, since no run could be won before.
	 *
	 * WHY A RUN RECORD CARRIES THE RUN BEFORE IT. A won run is replaced by the next one at once, in the same slot, and
	 * the next one shows the win line on its map; without these a player who quit after the win would lose the line.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunWonDay = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunWonTier = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	ECataclysmType LastRunWonCataclysm = ECataclysmType::None;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunWonPassivePoints = 0;

	/**
	 * The run before this one, when it was lost: the day, the tier, the arena died in and how many arenas there were.
	 * `UCataclysmEmpireRun::LastRunLostDay` and the three beside it; issue #3034, the coordinating session's ruling R1
	 * of 2026-12-04. A lost run is replaced by the next one at once, in the same slot, as a won one is, and the next one
	 * shows the lost-run line on its map.
	 *
	 * NO SCHEMA VERSION RAISED, by the same ruling. Since issue #2928 a save of an older version is refused, so raising
	 * it would lose the owner's run. A file written before these existed has none of the four, and each keeps its default,
	 * 0, which is "the run before was not lost": true of every such run, since no run could be lost before.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunLostDay = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunLostTier = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunLostArena = 0;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastRunLostArenas = 0;

	/**
	 * Whether the lost run ended because the player's corrupted double killed them, and the name of the dungeon it
	 * happened in, empty for the Cataclysm dungeon: `UCataclysmEmpireRun::bLastRunLostToTheDouble` and
	 * `LastRunLostDungeon`. Issue #2693. NO VERSION RAISED, for the reason above: a file without them reads as a loss in
	 * an arena of the Cataclysm dungeon, which every loss was before.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bLastRunLostToTheDouble = false;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FString LastRunLostDungeon;

	/**
	 * What the last defeat in this run awarded in empire upgrade points: `UCataclysmEmpireRun::LastEmpirePointsAwarded`,
	 * which the empire map shows as "(+x from the last dungeon defeated)". Issue #2733 slice 3, ruled by the coordinating
	 * session on 2026-11-17 (Q3). A SCHEMA VERSION, 6: the upgrade step to version 6 (removed 2026-11-27) wrote 0, no award, into a run written at 5.
	 *
	 * WHY IT IS SAVED NOW. Until slice 3 it was kept in memory only, and a loaded run showed the bank without the last
	 * award until its next clear. A walk's end now returns to the capital by a save and a load, so without this every
	 * return would lose it, at the moment it matters.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	double LastEmpirePointsAwarded = 0.0;

	/**
	 * The player's last clear of a dungeon of the empire: the day the walk had reached, what the dungeon was called and
	 * the whole days the walk spent. `UCataclysmEmpireRun::LastClearDay` and the two beside it, for the map's clear
	 * line. Issue #2733 slice 3 (Q6). A SCHEMA VERSION, 6: the upgrade step to version 6 (removed 2026-11-27) wrote "no clear" -- `INDEX_NONE`, empty
	 * and 0 -- into a run written at 5.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastClearDay = INDEX_NONE;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FString LastClearDungeonName;

	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastClearWalkDays = 0;

	/** `UCataclysmEmpireRun::LastClearWeakenedTheBossOf`. No version was raised: a file without it loads as `None`. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	ECataclysmType LastClearWeakenedTheBossOf = ECataclysmType::None;

	/**
	 * What the days of the last walk did while the player was away: `UCataclysmEmpireRun::LastDaysAway`, for the map's
	 * summary of them. Issue #2733 slice 3 (Q6). A SCHEMA VERSION, 6: the upgrade step to version 6 (removed 2026-11-27) wrote "no walk has ended" --
	 * days `INDEX_NONE`, nothing hit, nothing fallen, no surge -- into a run written at 5.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	FCataclysmDaysAway LastDaysAway;

	// ---- IDENTITY: what the run IS, not what the player has done in it. Issue #1471. ----
	//
	// COPIED BY `FCataclysmSaveGather::IdentityFrom`, and NOT A SCHEMA VERSION
	// BUMP, for `PartialDay`'s reason above: tier 1 and an empty list are what a
	// file written before these existed meant. `FCataclysmSaveApply::RunInto` puts them back; nothing in the game
	// calls it yet (#753).

	/** The difficulty tier the run is played at, 1 to 8. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 DifficultyTier = 1;

	/**
	 * `UCataclysmEmpireRun::bOpensWithTheTier`: whether the tree's circles, the gold of earlier runs and the city upgrade
	 * levels open with this run's tier. The owner's yes of 2026-12-30.
	 *
	 * FALSE IS WHAT A FILE WRITTEN BEFORE THIS FIELD EXISTED READS BACK AS, and what it meant: that run has everything
	 * open (`UCataclysmEmpireRun::OpenTier` answers 4) until its character finishes the tier. Every run the game begins
	 * since then writes true. NOT A SCHEMA VERSION BUMP, for `PartialDay`'s reason above.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bOpensWithTheTier = false;

	/**
	 * `UCataclysmEmpireRun::GoldOfThisRun`: the gold earned in this run and not yet spent. The rest of the balance is
	 * the gold of earlier runs, of which the run's open tier lets it use only so much. The owner's yes of 2026-12-30.
	 *
	 * ZERO IS WHAT A FILE WRITTEN BEFORE THIS FIELD EXISTED READS BACK AS. That run does not open with its tier
	 * (`bOpensWithTheTier` reads false), so all its gold can be used whatever this says. NOT A SCHEMA VERSION BUMP.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 GoldOfThisRun = 0;

	/** `UCataclysmEmpireRun::EarlierGoldUsed`: how much gold of earlier runs this run has used, counted against the open
	 *  tier's limit. Zero in a file written before 2026-12-30, as `GoldOfThisRun` is. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int64 EarlierGoldUsed = 0;

	/**
	 * The Cataclysms the run faces, in the order the run holds them.
	 *
	 * THE LIST ITSELF AND NOT THE SEED IT WAS DRAWN FROM, ruled 2026-10-29 as a
	 * judgement, for issue #1471's reasons: `UCataclysmRoster::ActiveFor` draws
	 * it from the seed the run BEGAN with, which this record does not keep --
	 * `RandomStreamSeed` is where the stream has got to -- and a second seed beside
	 * that one is a pair easily swapped. The list cannot drift.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<ECataclysmType> ActiveCataclysms;

	/**
	 * `UCataclysmEmpireRun::StoppedCataclysms`: the Cataclysms whose boss has died this run, in the order they died.
	 * Per-Cataclysm bosses, slice S3, 2026-12-09. NOT A SCHEMA VERSION BUMP, by the save rule of 2026-12-04: a file
	 * written before it reads it as empty, which is what every such file held, since no boss had died in a run that
	 * was not yet won.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<ECataclysmType> StoppedCataclysms;

	// ---- RESTORE: what `FCataclysmSaveApply::RunInto` needs that no field above holds. Issue #753, first step. ----
	//
	// GATHERED BY `FCataclysmSaveGather::SurgeScheduleFrom`, beside `RandomStreamSeed`. NOT A SCHEMA VERSION BUMP,
	// for `PartialDay`'s reason: a file written before these existed reads each as 0. A run restored from such a file
	// measures its next surge from day 0 and draws its two streams from 0, so it is not the run that was saved, and
	// nothing can make it so: what these hold was never written.

	/** `UCataclysmSurgeScheduler::LastSurgeDay`: the day the empty-board and city-fall surges measure from. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 LastSurgeDay = 0;

	/** Where `UCataclysmEmpireRun::CataclysmStream` had got to, from `GetCurrentSeed`, for `RandomStreamSeed`'s reason. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CataclysmStreamSeed = 0;

	/** Where `UCataclysmEmpireRun::ModifierStream` had got to, the same way. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 ModifierStreamSeed = 0;

	/** `UCataclysmEmpireRun::CorruptedStalkerSeed`, drawn from the seed the run began with like the two streams. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CorruptedStalkerSeed = 0;

	/**
	 * `UCataclysmEmpireRun::WalkSeedMask`, drawn from the seed the run began with like `CorruptedStalkerSeed`. Issue
	 * #2749 (B10). VERSION 8: a record written before the field is at version 7, and the upgrade step to version 8 (removed 2026-11-27) wrote 0 into it.
	 */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 WalkSeedMask = 0;

	// ---- THE EMPIRE UPGRADE TREE'S EVENT COUNTS, issue #2741 slice 3b. VERSION 9: a record written before them is at
	// version 8, and the upgrade step to version 9 (removed 2026-11-27) wrote 0, 0 and false into it. Each city upgrade's `BoughtDay` is in `Cities`. ----

	/** `UCataclysmEmpireRun::ClearsSinceLastSurge`, which Global Vigilance reads. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 ClearsSinceLastSurge = 0;

	/** `UCataclysmEmpireRun::CitiesReclaimed`, which Reclaimer's Resolve reads. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 CitiesReclaimed = 0;

	/** `UCataclysmEmpireRun::ReclaimedCityIds`: each reclaimed city once, the owner's text of 2026-12-17. Empty in a
	 *  save from before, which keeps `CitiesReclaimed` (R5); so a field with a default and no schema version bump. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	TArray<int32> ReclaimedCityIds;

	/** `UCataclysmEmpireRun::bSanctuaryLastStandSpent`: whether Last Stand Protocols has held in this run. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bSanctuaryLastStandSpent = false;

	// ---- THE EMPIRE TREE'S NINTH SLICE, issue #2741 slice 9. RUN RECORD VERSION 15: a record written before it is at
	// version 14, and the upgrade step to version 15 (removed 2026-11-27) wrote 0 and false into it. Each city's `bBailedOut` and each dungeon's `bBonus`
	// are in `Cities` and `Dungeons`. ----

	/** `UCataclysmEmpireRun::BonusDungeonsCleared`: Scout Parties' bonus dungeons cleared, which the kinds leave out. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 BonusDungeonsCleared = 0;

	/** `UCataclysmEmpireRun::bBribedThisSurge`: whether Bribery has been used since the last surge. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bBribedThisSurge = false;

	// ---- THE CLEANSE, issue #2838. RUN RECORD VERSION 16: a record written before it is at version 15, and
	// The upgrade step to version 16 (removed 2026-11-27) wrote false into it. ----

	/** `UCataclysmEmpireRun::bCleanseBoughtThisRun`: whether the cleanse city upgrade has been bought in this run. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bCleanseBoughtThisRun = false;

	// ---- RELENTLESS PURSUIT'S CLEARS IN A ROW, issue #2741 slice 5b. RUN RECORD VERSION 11: a record written before it is
	// at version 10, and the upgrade step to version 11 (removed 2026-11-27) wrote the run's clears into it when it records no death, else 0. ----

	/** `UCataclysmEmpireRun::ClearsSinceLastDeath`, which Relentless Pursuit reads. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	int32 ClearsSinceLastDeath = 0;

	// ---- STIMULUS PACKAGE'S FLAG, issue #2741 slice 6b. RUN RECORD VERSION 12: the upgrade step to version 12 (removed 2026-11-27) wrote false. ----

	/** `UCataclysmEmpireRun::bPopulationFellBelowHalf`, which Stimulus Package reads. */
	UPROPERTY(SaveGame, BlueprintReadWrite, Category = "Cataclysm|Save")
	bool bPopulationFellBelowHalf = false;
};

/**
 * The three records the design defines, for anything that has to treat all of
 * them alike.
 *
 * WHAT USES IT IS THE TESTS, and that is the point. A check that every record
 * type has its own name and version, or that every record writes
 * its version first, is only worth anything if it cannot miss one. A list here
 * that a reviewer can compare against `docs/Save_System_Design.md` section 1 is
 * harder to leave a record out of than three separate tests are.
 */
CATACLYSM_API TArray<TSubclassOf<UCataclysmSaveRecord>> CataclysmSaveRecordClasses();
