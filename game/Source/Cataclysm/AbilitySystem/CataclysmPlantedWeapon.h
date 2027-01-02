// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmPlantedWeapon.generated.h"

class ACataclysmGroundZone;
class UStaticMeshComponent;
struct FGameplayTagContainer;

/**
 * A weapon driven into the ground and left standing there until it is pulled
 * free.
 *
 * WHAT ASKS FOR IT. The Greatsword's Buried Fire: "drive the greatsword into
 * the ground and leave it there. It burns everything within 4 meters and grows
 * hotter every second it stands. Pull it free within 10 seconds to erupt for
 * damage that rises with how long you left it. You fight unarmed until you do."
 * Its row states `DisarmsUntilRecalled=1`, and until 2026-09-02 nothing read it.
 *
 * AN ACTOR RATHER THAN STATE ON THE ABILITY, AND THE PROJECT OWNER CHOSE THIS
 * ROUTE OVER TWO OTHERS. The reason is `UCataclysmWeaponSlotsComponent::
 * UnequipWeapon`: its first act is `GrantedHandles.TakeFromAbilitySystem`, which
 * revokes every ability the weapon granted. Any design where the disarm actually
 * takes the weapon's abilities away destroys the skill instance that would be
 * holding the sword's position -- the skill would delete the state its own
 * second press needs. A world object cannot be revoked by an ability system.
 *
 * IT IS ALSO WHERE THE QUESTION "IS THIS CHARACTER HOLDING ANYTHING?" IS
 * ANSWERED. `HeldBy` is asked by `UCataclysmSkillTemplate::CanActivateAbility`,
 * which refuses the weapon's other skills while the sword is in the ground, and
 * by `ACataclysmPlayerCharacter::RefreshWeaponMeshes`, which draws empty hands.
 * That is the same shape `UCataclysmMovementSkill::IsBeingWalkedByASkill` takes
 * and its header gives the reason: asking means nothing has to be written onto
 * the character and nothing has to be cleared when the owner dies.
 *
 * NOTHING IS ACTUALLY REVOKED, THEREFORE. The disarm is a refusal rather than a
 * removal. Two things follow and both are wanted: the skill that planted the
 * sword is still granted, so the second press reaches it; and a character cannot
 * be left permanently weaponless by a plant that went wrong, because there is
 * nothing to give back -- only an actor to destroy.
 *
 * ITS LIFETIME BELONGS TO THE SKILL THAT PLANTED IT, WHICH IS THE OPPOSITE OF
 * `ACataclysmTether`. That one outlives the projectile that made it, because the
 * bolt lands and the line holds for eight seconds afterwards. This one does not
 * outlive anything: Buried Fire stays active for as long as the sword stands, so
 * that the second press arrives as input to a running ability rather than as a
 * fresh activation the Special slot's five second cooldown would refuse. One
 * owner, one end.
 *
 * NO MESH. The sword in the ground is invisible, for the reason
 * `ACataclysmGroundZone` gives about the patch it stands in: this project has
 * almost no art content, and the effect is the only evidence either is there.
 * What the character is holding IS emptied, so a planted greatsword is visible
 * as empty hands. Issue #811 covers the rest.
 */
UCLASS()
class CATACLYSM_API ACataclysmPlantedWeapon : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmPlantedWeapon();

	/**
	 * Drive a weapon into the ground and return it, or null if it could not be.
	 *
	 * @param InCaster        whose skill this is, and who fights unarmed until
	 *                        it is pulled free
	 * @param Where           the spot it is driven into
	 * @param InWeaponType    what is standing in the ground. Recorded rather than
	 *                        acted on; see the field below
	 * @param InFire          the patch of burning ground the plant left, which
	 *                        this grows hotter. Null leaves nothing to grow
	 * @param InMorePerSecond percentage points of more damage per second stood,
	 *                        which is the row's `MoreDamagePer` beside
	 *                        `ScalingSource=Second`
	 */
	static ACataclysmPlantedWeapon* Plant(AActor* InCaster, const FVector& Where,
										  const FString& InWeaponType,
										  ACataclysmGroundZone* InFire,
										  float InMorePerSecond);

	/**
	 * The weapon this character has left in the ground, or null.
	 *
	 * A SEARCH RATHER THAN A REGISTER, and the world holds one of these at a
	 * time in ordinary play. The alternative -- a map from character to sword
	 * kept on a static -- would have to be swept for characters that died, were
	 * destroyed, or left the level, which is the argument
	 * `UCataclysmCurseSpread` gives for being a component rather than a map.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Planted Weapon")
	static ACataclysmPlantedWeapon* HeldBy(const AActor* Who);

	/**
	 * What an unarmed swing is worth: the flat attack damage base a character has while their weapon stands in the
	 * ground. Issue #1166. ONE FIGURE FOR EVERY CLASS, RULED 2026-10-05 by the coordinating session under the owner's
	 * delegation of unstated numbers, a labelled judgement: no unarmed figure exists anywhere in the design. Path of
	 * Exile's unarmed attack has base physical damage 2-5, 2-6 or 2-8 by class (poedb.tw/us/Unarmed, fetched
	 * 2026-10-05), far below any weapon; this game's weapon bases run from 26 to 84.
	 */
	static constexpr float UnarmedAttackDamage = 6.0f;

	/**
	 * Whether this character fights unarmed now: their weapon stands in the ground and has not been handed back.
	 *
	 * ASKED BY `UCataclysmEquipmentComponent` EVERY TIME IT WORKS OUT THE CHARACTER'S STATS, rather than set once.
	 * Anything may refresh the stats during the ten seconds -- a kill counted on a weapon, a dungeon rule, a spent
	 * point -- and each of those must find the character still unarmed without being told.
	 */
	static bool LeavesUnarmed(const AActor* Who);

	/**
	 * Gives the weapon's own stats back while the sword still stands. Called by the recall just before its eruption
	 * is priced: the eruption is the weapon's own blow and is sized by how long the sword stood, so the sword has to
	 * be there and the character has to be holding its damage again. Everything else that ends the plant returns the
	 * stats through `EndPlay`.
	 */
	void HandBack();

	/**
	 * How long it has stood, in seconds.
	 *
	 * COUNTED RATHER THAN SUBTRACTED FROM THE WORLD CLOCK, and the reason is
	 * that both things that read it have to be testable. A world built by
	 * `UWorld::CreateWorld` is never ticked, so its clock does not advance and
	 * its timers never fire; a test drives `GrowHotter` by hand instead, exactly
	 * as it drives `UCataclysmSelfBuffSkill::SecondPassed` and
	 * `UCataclysmGroundZone::Sweep`. Two clocks would let the heat and the
	 * eruption disagree about how long the same sword had been standing.
	 */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Planted Weapon")
	float SecondsPlanted() const { return static_cast<float>(SecondsStood); }

	/**
	 * One second of standing: count it, and make the fire around it fiercer.
	 *
	 * "IT BURNS EVERYTHING WITHIN 4 METERS AND GROWS HOTTER EVERY SECOND IT
	 * STANDS." The row's `MoreDamagePer=12` with `ScalingSource=Second` is one
	 * number read by two things -- this, and the eruption's damage -- because the
	 * sentence after it says the eruption rises the same way. Two parameters
	 * would let the burning and the eruption drift apart, and the row states one.
	 *
	 * FROM THE FIGURE THE PATCH STARTED AT, NOT FROM THE ONE IT HAS NOW. Raising
	 * the current figure by a proportion every second would compound: at 12% a
	 * second, ten seconds would be 3.1 times rather than 2.2. The design's `more`
	 * bucket is a rate multiplied by a count, which is what
	 * `UCataclysmSkillTemplate::ScaledDamagePercent` does with the same two
	 * numbers.
	 *
	 * Public so a test can drive it without a world that ticks.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Planted Weapon")
	void GrowHotter();

	/**
	 * Which weapon type is standing in the ground.
	 *
	 * RECORDED RATHER THAN LOAD-BEARING, AND THAT IS WORTH SAYING PLAINLY. It is
	 * what the log names and what anything asking "what has this character left
	 * behind" would read. Nothing is given back from it, because nothing was
	 * taken: the disarm is a refusal, and the hands are filled again from what is
	 * still worn. It would become load-bearing the day the disarm really
	 * unequips, which is issue #1166's territory.
	 */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Planted Weapon")
	FString WeaponType;

	/** Whose sword it is. Empty hands and refused skills are theirs. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Planted Weapon")
	TWeakObjectPtr<AActor> Caster;

	/** How many seconds it has stood. Read by tests; see `SecondsPlanted`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Planted Weapon")
	int32 SecondsStood = 0;

	/** The patch of burning ground it stands in, which it makes fiercer. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Planted Weapon")
	TWeakObjectPtr<ACataclysmGroundZone> Fire;

	/** Percentage points of more damage per second stood. `MoreDamagePer`. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Planted Weapon")
	float MorePerSecond = 0.0f;

	/** What that patch dealt per second when the sword went in. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Planted Weapon")
	float FireStartedAt = 0.0f;

	/** Seconds between one count of standing and the next. */
	static constexpr float SecondsPerCount = 1.0f;

	/**
	 * Come back by itself after `Seconds`: the weapon is destroyed then, which fills the hands again (`EndPlay`).
	 *
	 * FOR A WEAPON THAT OUTLIVES THE SKILL THAT PUT IT IN THE GROUND, which is the opposite of Buried Fire's. The War
	 * Greatsword's Sundering Throw (issue #2972) is a throw: the skill ends when the sword lands, and the plan's reading
	 * 10, accepted 2026-11-28, has it come back by itself at 5 s rather than at a second press. So the sword keeps its
	 * own time, as `ACataclysmTether` outlives the bolt that made it. Nought or less sets nothing; a second call
	 * replaces the first.
	 */
	void ReturnAfter(float Seconds);

	/** With what is seen as it does: this skill's `ECataclysmVisualMoment::Recalled`, and its user's movement. Unset it is simply back in the hand. */
	void ComesBackAs(FName SkillRow, FName DamageType);
	/** Shows that now, for a weapon that was at this place. */
	static void ShowItComeBack(AActor& Whose, FName SkillRow, FName DamageType, const FVector& From);

	/** Whether this weapon is keeping its own time to come back (`ReturnAfter`). Read by tests. */
	bool ComesBackByItself() const { return bComesBackByItself; }

	/**
	 * Lie on the ground until the caster fetches it by walking within `FetchReachCm` (`FetchNear`). Cleaving Blow's
	 * skill enchantment, WAR-AXE-H-7, accepted by the coordinating session 2026-12-13: "the axe flies up to 8 metres,
	 * chops the first enemy ... and drops beside it; until you walk over it you fight unarmed".
	 *
	 * IT KEEPS NO TIME OF ITS OWN. It comes back when it is fetched, when the caster dies
	 * (`UCataclysmSkillEffects::MarkDead`), and when the floor is cleared, a floor change or a save's restore
	 * (`UCataclysmFloorContents::ClearTheFloor`, through `ReturnEveryWeaponWaitingToBeFetched`). Those three are the
	 * building session's judgement accepted with the proposal: a weapon left on a floor the player has left could never
	 * be walked over.
	 */
	void WaitToBeFetched();

	/** Whether this weapon is lying to be fetched (`WaitToBeFetched`). */
	bool WaitsToBeFetched() const { return bWaitsToBeFetched; }

	/**
	 * How near, in centimetres and measured flat, the caster must walk to a weapon lying to be fetched to pick it up:
	 * 1.5 m, the reach a Reaper Soul is taken from (`ACataclysmReaperSoul::PickUpReachCm`), so the two things lying on
	 * a floor to be walked over are taken alike. A judgement of the building session, accepted with the proposal.
	 */
	static constexpr float FetchReachCm = 150.0f;

	/**
	 * Give `Taker` back their weapon when it is lying to be fetched within `FetchReachCm` of them. Called every frame by
	 * the player controller, beside the Souls it takes (`ACataclysmReaperSoul::TakeSoulsNear`); tests call it with the
	 * pawn. A weapon in the ground for any other reason is left alone: Buried Fire's is pulled free by its second press,
	 * Sundering Throw's comes back by itself.
	 *
	 * @return whether a weapon was fetched
	 */
	static bool FetchNear(AActor* Taker);

	/**
	 * Destroy every weapon in `World` lying to be fetched, which hands each back (`EndPlay`). Called when the floor is
	 * cleared. Returns how many went.
	 */
	static int32 ReturnEveryWeaponWaitingToBeFetched(UWorld& World);

	/**
	 * Draw the weapon `InSkillTags` name lying flat on the ground, its blade pointing the way it flew from `CameFrom`.
	 * ONLY WHEN THE MESH LOADS, through the table and lookup a buried weapon uses (`UCataclysmBuriedWeapon::
	 * WeaponBaseFor`, `UCataclysmWeaponMeshes::MeshFor`): third-party art absent from every worktree, so without it
	 * nothing is drawn and the weapon works the same. No collision.
	 *
	 * @param Kept  how well kept it is drawn (`UCataclysmBuriedWeapon::KeptOf`)
	 * @return whether a weapon is drawn
	 */
	bool DrawLying(FName Base, const FVector& CameFrom, float Kept);

	/** How far before the user a weapon driven into the ground stands, and how deep its striking part is in the floor. */
	static constexpr float InTheGroundAheadCm = 48.0f;
	static constexpr float InTheGroundDeepCm = 18.0f;

	/**
	 * Draw the weapon `InSkillTags` name standing with its point in the ground, glowing, and round it what the skill shows (`Open`), both
	 * stronger with every second until `FullAtSeconds`. The weapon only when its mesh is here, as for `DrawLying`.
	 */
	void ShowAs(const FGameplayTagContainer& InSkillTags, FName SkillRow, FName DamageType, float RadiusCm, float FullAtSeconds);

	/** The weapon drawn lying on the ground or standing in it, or null when no mesh loaded. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> DrawnWeapon;

protected:
	virtual void BeginPlay() override;

	/**
	 * Fills the character's hands again, whatever destroyed the sword.
	 *
	 * HERE RATHER THAN IN THE SKILL, so that a sword destroyed by something the
	 * skill never hears about -- a level change, an editor delete -- still leaves
	 * the character holding something. The skill's own end destroys this actor
	 * and therefore comes through here too.
	 */
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/**
	 * Gives the actor a position at all.
	 *
	 * For the reason `ACataclysmGroundZone` states: an actor with no root
	 * component reports its location as the world origin however it was spawned,
	 * and where the sword is standing is the whole of what the eruption needs.
	 */
	UPROPERTY()
	TObjectPtr<class USceneComponent> Anchor;

	/** Asks the player character to draw its hands again. Harmless for anyone else. */
	void RedrawTheHandsOf(AActor* Who) const;

	/** Works the character's stats out again, which is what makes a plant, a hand-back and a return take effect. */
	void RefreshTheStatsOf(AActor* Who) const;

	/** Makes `DrawnWeapon` for the weapon these tags name, once, and answers its base; none when there is no mesh for it here. */
	FName MakeItsModel(FName Base, float& OutScale);

	/** What `ShowAs` began, ended with the weapon, and when it is at its fullest. */
	TArray<TWeakObjectPtr<UObject>> Looks;
	float LooksFullAtSeconds = 0.0f;

	/** The cracks it stands among glow as a share of their brightest: "glowing cracks that brighten every second" (the approved page). */
	void GlowTheCracks(float Share) const;

	/** Whether `HandBack` has run. The sword still stands and the hands are still empty; only the stats are back. */
	bool bHandedBack = false;

	FTimerHandle CountTimer;

	/** `ReturnAfter`'s time, and whether it was set. */
	FTimerHandle ReturnTimer;
	bool bComesBackByItself = false;
	/** `ComesBackAs`. */
	FName SeenComingBackAs;
	FName SeenComingBackIn;
	/** `WaitToBeFetched` was called. */
	bool bWaitsToBeFetched = false;

	/** The end of `ReturnAfter`'s time: the weapon leaves the ground. */
	void ComeBack();
};
