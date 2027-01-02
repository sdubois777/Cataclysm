// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayTagContainer.h"
#include "CataclysmLodgedWeapon.generated.h"

class UStaticMeshComponent;

/**
 * A thrown weapon left standing in the creature it struck, for a set number of seconds, and then gone back to the
 * thrower's hand.
 *
 * WHAT ASKS FOR IT. Gravepoint's skill enchantment, DTH-DAG-H-6, ruled by the coordinating session on 2026-12-12 with
 * option (b), "the fixed lock and a dagger drawn in the wound in the Sundering Throw pattern": "Gravepoint can be thrown
 * at an enemy up to 10 meters away, still dealing 40% more if it faces away; the dagger stays in the wound and Gravepoint
 * cannot be used again until it returns 4 seconds later". `UCataclysmStrikeSkill::StrikeThrownLodgesSecondsStat` is the
 * stat; the throw is `UCataclysmStrikeSkill::ThrowTheBlow`.
 *
 * A PICTURE AND A CLOCK, AND NOTHING THAT DEALS DAMAGE. The wait itself is kept by the skill
 * (`UCataclysmStrikeSkill::LodgedSecondsLeft`), which is what refuses the next use, so the refusal holds when the
 * struck creature dies or is removed and this component goes with it. This component only draws the weapon in the
 * wound and takes it away when the wait is over. It is not `UCataclysmBuriedWeapon`: that one leaps on when its host dies
 * and deals blows; this one does neither. It is not `ACataclysmPlantedWeapon` either, which disarms every skill of the
 * weapon until it comes back; the sentence refuses Gravepoint alone.
 *
 * DRAWN ONLY WHEN THE MESH LOADS, by `UCataclysmBuriedWeapon::DrawWeaponIn`, the same drawing a buried axe gets. The
 * weapon meshes are third-party art absent from every worktree (`game/docs/weapon-source-assets.md`); without them the
 * component still stands for its seconds and nothing is drawn.
 *
 * ONE PER CREATURE. A second lodging in the same creature moves the drawn weapon and restarts its clock.
 */
UCLASS(ClassGroup = (Cataclysm))
class CATACLYSM_API UCataclysmLodgedWeapon : public UActorComponent
{
	GENERATED_BODY()

public:
	/**
	 * Leave a weapon in `Host`, drawn as `Base` in the side `CameFrom` faces, for `Seconds`. Null when the host is not valid or
	 * `Seconds` is not above nought. `Base`: the one that was thrown (`UCataclysmBuriedWeapon::BaseOf`), `Kept`: how well kept (`KeptOf`).
	 */
	static UCataclysmLodgedWeapon* LodgeIn(AActor* Host, const FGameplayTagContainer& InSkillTags,
										   const FVector& CameFrom, float Seconds, FName Base, float Kept);

	/** The weapon lodged in `Host`, or null. Read by tests. */
	static UCataclysmLodgedWeapon* In(const AActor* Host);

	/** The weapon drawn in the creature, or null when no mesh loaded. Read by tests. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DrawnWeapon;

	/** The tags of the skill that threw it. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Lodged Weapon")
	FGameplayTagContainer SkillTags;

	/** Take the weapon out of the wound and remove this component: the wait is over. */
	void GoBack();

protected:
	/** Takes the drawn weapon away with the component, however the component ends. */
	virtual void OnComponentDestroyed(bool bDestroyingHierarchy) override;

private:
	/** Runs `GoBack` when the seconds are up, as Sundering Throw's sword is brought back (`ReturnAfter`). */
	FTimerHandle GoesBack;
};
