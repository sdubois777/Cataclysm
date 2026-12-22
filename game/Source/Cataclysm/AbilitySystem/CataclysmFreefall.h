// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "CataclysmFreefall.generated.h"

class UCataclysmAbilitySystemComponent;

/**
 * Freefall, the Singularity's level 50 choice (`Singularity_capstone_50`, option 2, 2026-12-22): "When you use a melee attack
 * with no enemy in its reach, you first move at once to the nearest enemy within 8 metres, at most once every 3 seconds."
 *
 * "IN ITS REACH" IS A DISTANCE AND NOT A DIRECTION: an enemy behind the player, as near as the attack reaches, is in reach.
 *
 * A MOVE THE PLAYER DID NOT CHOOSE THE END OF, so it goes by the rule of every such move (`UCataclysmMovement::
 * MayBePlacedBesideInSight`): only to an enemy in sight, with room beside it, never into a chasm and never out of a 1 On 1
 * arena. An enemy that fails is passed over for the next nearest, and with none the player stays and the attack is made where
 * they stand. The 3 seconds begin only with a move that was made.
 *
 * WHO ASKS: every melee strike as it is used (`UCataclysmStrikeSkill::GoToTheNearestEnemy`), the basic attack's among them; and
 * the player's click on an enemy out of the basic attack's reach, which would otherwise walk there and never use the attack
 * from afar (`ACataclysmPlayerController`). A melee MOVEMENT skill is not asked about: it moves its user itself.
 */
UCLASS()
class CATACLYSM_API UCataclysmFreefall : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** How far, in metres, the player looks for the nearest enemy. Nought for a character without the choice. */
	static const TCHAR* MetresStat;

	/** "At most once every 3 seconds". */
	static constexpr float EverySeconds = 3.0f;

	/** Whether an attack with these tags is one the sentence is about: tagged melee. */
	static bool IsAMeleeAttack(const FGameplayTagContainer& SkillTags);

	/**
	 * The enemy a melee attack reaching `ReachCm` would first move its user to, now, or null: the choice held, its 3 seconds
	 * over, no enemy within the reach, and the nearest one the player may be put beside. Moves nobody.
	 */
	static AActor* WhereTo(const UCataclysmAbilitySystemComponent* System, const FGameplayTagContainer& SkillTags,
						   float ReachCm);

	/** Whether the basic attack, used now, would first move its user to an enemy, with `Clicked` near enough to be one. */
	static bool BasicAttackWouldMove(const UCataclysmAbilitySystemComponent* System, const AActor* Clicked);

	/** A move was made: the 3 seconds begin. */
	static void NoteMoved(UCataclysmAbilitySystemComponent* System);
};
