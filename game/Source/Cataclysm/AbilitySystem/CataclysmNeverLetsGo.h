// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"

#include "CataclysmNeverLetsGo.generated.h"

class AActor;

/**
 * Never Lets Go, the Ravager's `Ravager_capstone_25` option 2: "When you walk away from an enemy within 4 metres that
 * carries your Cripple, it is dragged along at the same distance, unless it is preparing an attack marked on the ground. A
 * Movement skill leaves it behind." The owner, 2026-12-21.
 *
 *   - WHAT THE CHARACTER'S OWN STEP ADDED TO THE DISTANCE is what the enemy is drawn back, each frame, so the two keep the
 *     distance they had. A step toward it, or one past it that takes nobody further away, draws nothing. The step is read
 *     from the character's walking velocity, so a shove, a pull or a teleport of the character drags nobody.
 *   - IT IS A STEADY PULL (`UCataclysmSkillEffects::DrawSteadily`): a Boss is drawn as far as any enemy, resistance to
 *     crowd control shortens it, and an immunity stops it.
 *   - NOT WHILE A MOVEMENT SKILL CARRIES THE CHARACTER, not while the enemy's marker stands on the ground, and not while the
 *     enemy is in the charge that marker announced, or the charge would leave the lane it was drawn in.
 *   - WHAT STANDS FIXED TO THE FLOOR IS NOT MOVED (`ACataclysmFloorSourceCharacter`), nor what nothing moves.
 *
 * GENRE: Dota 2's Flaming Lasso and League of Legends' Skarner drag the enemy behind the one who walks.
 */
UCLASS()
class CATACLYSM_API UCataclysmNeverLetsGo : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	/** How near, in metres, an enemy carrying the character's Cripple is dragged from. Nought for no such option. */
	static const TCHAR* WithinMetresStat;

	/** Whether `Enemy` carries a Cripple that `Character` applied. */
	static bool CarriesCrippleOf(const AActor* Enemy, const AActor* Character);

	/**
	 * One frame in which `Character` walked at `Velocity` for `StepSeconds`, called after the walk.
	 *
	 * @return how many enemies were dragged
	 */
	static int32 Step(AActor* Character, const FVector& Velocity, float StepSeconds);
};
