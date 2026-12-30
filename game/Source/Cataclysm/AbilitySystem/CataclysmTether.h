// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "CataclysmTether.generated.h"

class UGameplayAbility;

/**
 * A burning line holding two creatures within a stated distance of each other.
 *
 * WHAT ASKS FOR IT. The Whip's Tether: "Bind two enemies within 12 meters
 * together with a burning line. Neither can move more than 5 meters from the
 * other, the line sets alight anything that touches it, and if either tries to
 * break away both are dragged back together." Its row states `TetherTargets=2`,
 * `TetherLength=5` and `TetherDuration=8`, and until 2026-09-02 nothing read any
 * of the three.
 *
 * AN ACTOR RATHER THAN A COMPONENT ON EACH END, WHICH IS THE OPPOSITE CHOICE
 * FROM `UCataclysmPinnedLine`. That one records a fact -- these creatures were
 * pinned by one throw -- and does nothing until somebody dies, so a component
 * destroyed with its owner is exactly right. This one has to keep acting: it
 * measures a distance, moves two creatures and burns whatever is between them,
 * several times a second. Putting that on both ends would mean two copies of one
 * timer doing the same work and disagreeing whenever one of them ran first.
 *
 * IT OUTLIVES THE SKILL THAT MADE IT, which is the argument
 * `UCataclysmCurseSpread` gives. Tether is a Projectile and ends in the frame its
 * bolt lands; the line it made holds for eight seconds afterwards.
 *
 * IT DESTROYS ITSELF WHEN EITHER END IS GONE. A tether to a corpse is not a
 * tether, and the row says nothing about the survivor staying bound to anything.
 * `SetLifeSpan` handles the ordinary case of the eight seconds running out.
 */
UCLASS()
class CATACLYSM_API ACataclysmTether : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmTether();

	/**
	 * How often the line measures itself, in seconds.
	 *
	 * FOUR TIMES A SECOND, WHICH IS A COMPROMISE BETWEEN TWO FAILURES. Checking
	 * once a second -- the rate `UCataclysmSkillEffects::BaseSecondsPerTick`
	 * uses for damage over time -- would let a creature run most of a second past
	 * the limit and then snap back, which reads as a bug rather than as a rope.
	 * Checking every frame would rebuild the burning effect sixty times a second
	 * for every creature standing on the line, and a burn is single-stack so
	 * fifty-nine of those would be refreshing what the sixtieth had just applied.
	 *
	 * NOT A PER-FRAME TICK, FOR THE REASON `ACataclysmGroundZone` GIVES: the work
	 * is a sweep, and a tick would run it sixty times more often for the same
	 * result.
	 */
	static constexpr float SecondsPerCheck = 0.25f;

	/**
	 * Bind creatures together and return the line, or null if it could not be.
	 *
	 * EXACTLY TWO, AND MORE THAN TWO IS REFUSED RATHER THAN TRUNCATED. "Neither
	 * can move more than 5 meters from the other" is a sentence about a pair, and
	 * three creatures on one line would need a rule about which distances are
	 * measured that the row does not give. The caller decides how many to gather;
	 * `TetherTargets` is that number and it states 2.
	 *
	 * FEWER THAN TWO IS THE ORDINARY FAILURE and it is not an error. A Tether
	 * cast at a lone enemy has nothing to bind it to, so it binds nothing and the
	 * bolt still flies and still burns what it hits.
	 *
	 * @param Caster            whose skill this is. Kept so the burning line is
	 *                          credited to the player and so it knows whose
	 *                          enemies to look for along itself
	 * @param Pair              the two creatures. Anything invalid is refused
	 * @param MaxSeparationCm   how far apart they may get before being dragged
	 *                          back. `TetherLength`
	 * @param DurationSeconds   how long the line holds. `TetherDuration`
	 * @param LineHalfWidthCm   how close something must come to the line to be
	 *                          set alight by it. The skill's own `Radius`
	 * @param BoundBy           the skill that bound it, or null. Every burn the
	 *                          line lays names it and is priced with it, as a
	 *                          projectile's burn is with its firing skill.
	 *                          Issue #1585
	 */
	static ACataclysmTether* Bind(AActor* Caster, const TArray<AActor*>& Pair,
								  float MaxSeparationCm, float DurationSeconds,
								  float LineHalfWidthCm,
								  const UGameplayAbility* BoundBy = nullptr);

	/**
	 * Join two of the caster's own creatures with a line that Cripples every enemy on it, and return the line, or null.
	 *
	 * BONE CHOIR'S SKILL ENCHANTMENT, DTH-STF-U-4 (accepted by the coordinating session 2026-12-19): "one mage at your
	 * feet and one where you aim, joined by a line of grave-cold that Cripples every enemy crossing it 40% for 2
	 * seconds". THE SAME LINE AS `Bind`'s, WITH TWO DIFFERENCES: nothing is dragged (the two ends are the caster's
	 * minions, and the sentence holds no distance between them), and an enemy on it is Crippled rather than set alight.
	 * EACH CHECK CRIPPLES AGAIN, so an enemy standing on the line, or crossing it again, is Crippled again (ruled
	 * 2026-12-19: "each line Cripples on each crossing"); a second Cripple of the same size only refreshes the first.
	 * NO LIFESPAN: it holds while both ends live, as a mage stands until it is destroyed.
	 *
	 * @param CripplePercent  how much slower an enemy on the line moves and attacks
	 * @param CrippleSeconds  for how long
	 * @param JoinedBy        the skill that joined it, or null: whose element the Cripple is
	 */
	static ACataclysmTether* Join(AActor* Caster, AActor* First, AActor* Second, float LineHalfWidthCm,
								  float CripplePercent, float CrippleSeconds,
								  const UGameplayAbility* JoinedBy = nullptr);

	/**
	 * One measurement of the line: drag if it is stretched, burn what touches it.
	 *
	 * PUBLIC SO A TEST CAN DRIVE IT. A world built by `UWorld::CreateWorld` is
	 * never ticked and its timer manager never fires, which is the same reason
	 * `UCataclysmSelfBuffSkill::RepeatTick` and `UCataclysmGroundZone::Sweep` are
	 * public.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Tether")
	void Check();

	/** Whether both ends are still alive, so the line still holds. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Tether")
	bool IsHolding() const;

	/** What it is drawn as taut as, from 0 at `SlackUntil` of its length or less to 1 at the whole of it. A line that holds no distance: 0. */
	float Tautness() const;
	static constexpr float SlackUntil = 0.6f;

	/** Draws it, or moves what is drawn to where its ends are now. Its tick calls this; public because a test's clock moves no actor. */
	void DrawItself();

	/** Whether the skill that made it has a look for it and it is drawn. */
	bool IsDrawn() const { return Drawn.HasBegun(); }

	/** How far apart the two ends are right now, along the ground. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Tether")
	float SeparationCm() const;

	/** How many checks have had to drag the two ends back. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Tether")
	int32 TimesDragged = 0;

	/** How many bystanders the last check set alight. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Tether")
	int32 LastCheckLit = 0;

	/** How many enemies the last check Crippled, on a line `Join` made. Read by tests. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Tether")
	int32 LastCheckCrippled = 0;

	/** One end of the line. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Tether")
	TWeakObjectPtr<AActor> First;

	/** The other. */
	UPROPERTY(BlueprintReadOnly, Category = "Cataclysm|Tether")
	TWeakObjectPtr<AActor> Second;

protected:
	virtual void BeginPlay() override;
	/** Only to keep what is drawn on both ends, and only for a line that is drawn: everything it does is `Check`'s. */
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	/** What it is drawn with, and as which skill: read as it is made, since the line outlives the skill. */
	FCataclysmLineBetween Drawn;
	/** Whom the last check of a line `Join` made found on it: what it does to them is drawn as they step onto it. */
	TArray<TWeakObjectPtr<const AActor>> OnTheLine;
	FName LooksAs;
	FName LooksDamageType;
	void KeepItsLooks(const UGameplayAbility* MadeBy);
	/** Whether another line of the same skill is drawn between the same two. */
	bool IsDrawnByAnother() const;
	/** Whose skill made it. The burn is credited to this character. */
	UPROPERTY()
	TWeakObjectPtr<AActor> Caster;

	/**
	 * The skill that bound it, or none. Issue #1585, ruled 2026-11-01: handed to every burn the line lays, so each
	 * tick names the skill and a kill by the burn carries the skill's tags to the caster's rows.
	 *
	 * AND SO THE BURN IS PRICED WITH THE SKILL, as a projectile's burn is with its firing skill (ruled the same day,
	 * Q3). `UCataclysmSkillEffects::ApplyDamageOverTime` reads three things off it when the burn is laid: it lays
	 * nothing while the skill's current use deals no damage (`bThisUseDealsNoDamage`), it asks the caster's damage
	 * over time rows with the skill's tags as well as the burn's, and it leaves Withered Touch off a burn whose
	 * skill's current use names a minion in `FreeRepeatCastBy`. All three are the skill's state WHEN THE LINE LAYS THE
	 * BURN, not when it was bound.
	 *
	 * WEAK, because the line outlives the use: a skill whose grant is removed names nothing once its instance is gone.
	 * Not a UPROPERTY, as `ACataclysmProjectile::FiringSkill` is not. FOR THAT CASE THE LINE KEEPS THE SKILL'S TAGS,
	 * `SkillTagsItWasBoundWith` (issue #2683).
	 */
	TWeakObjectPtr<const UGameplayAbility> SkillThatBoundIt;

	/**
	 * The tags of the skill that bound the line, or empty. Issue #2683, ruled by the coordinating session 2026-11-01.
	 * Kept by `Bind` beside `SkillThatBoundIt`, and handed to the burn the line lays ONLY WHEN THAT SKILL HAS GONE, as
	 * a projectile whose firing skill has gone hands its own (#2475): so a kill by the burn still carries them, with no
	 * skill name. IDENTITY ONLY (J1): such a burn is priced with no skill, as it was before this.
	 */
	FGameplayTagContainer SkillTagsItWasBoundWith;

	/**
	 * The row of the skill that bound the line, captured by `Bind`, or None. Issue #2764, slice 2a. Handed to the burn
	 * the line lays, so the burn credits that skill and is sized by its level even after the skill has gone.
	 */
	FName SkillRowItWasBoundWith;

	/** How far apart the two ends may get. `TetherLength`. */
	float MaxSeparationCm = 0.0f;

	/** How close something must come to the line to be set alight. */
	float LineHalfWidthCm = 0.0f;

	/** On a line `Join` made, how much an enemy on it is Crippled, and for how long; nought on a `Bind` line. */
	float CripplePercent = 0.0f;
	float CrippleSeconds = 0.0f;

	/** The element the Cripple is laid as: the joining skill's. */
	FName CrippleDamageType;

	FTimerHandle CheckTimer;

	/**
	 * Gives the actor a position at all.
	 *
	 * For the reason `ACataclysmGroundZone` states: without a root component an
	 * actor has no transform, so every one of them would sit at the world origin.
	 */
	UPROPERTY()
	TObjectPtr<class USceneComponent> Anchor;
};
