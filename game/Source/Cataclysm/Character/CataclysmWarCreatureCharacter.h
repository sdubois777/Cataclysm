// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Character/CataclysmWarFormation.h"
#include "CataclysmWarCreatureCharacter.generated.h"

class ACataclysmProjectile;
class ACataclysmTelegraphMarker;
class UAnimSequence;

/**
 * What every War creature shares: a squad, the squad's formation, its leader's orders and what the leader's death does.
 * Slices S1 to S4d of War creature squads, 2026-12-12 and 2026-12-13 (`docs/Proposal_War_Creatures.md`).
 *
 * ITS BODY AND ITS CLIPS ARE ITS BASE CLASS'S, `ACataclysmDressedCreatureCharacter`, where they moved from here on
 * 2026-12-21 so that the Void's creatures can wear a body without being War creatures. That class says what a subclass
 * sets in its constructor; a War creature may name an order clip and a hold clip as well. Each is a Paragon hero in a
 * chosen skin (slice 1a, 2026-12-10), and every Paragon hero's hit reactions are ADDITIVE (`AAT_LocalSpaceBase` in each
 * `.uasset`, read 2026-12-10).
 */
UCLASS(Abstract)
class CATACLYSM_API ACataclysmWarCreatureCharacter : public ACataclysmDressedCreatureCharacter
{
	GENERATED_BODY()

public:
	ACataclysmWarCreatureCharacter();

	/**
	 * THE OTHER LIVING MEMBERS OF ITS SQUAD: the War creatures sharing its `PackGroup`, itself left out, empty when it
	 * is in none. A creature with no target of its own takes one a squadmate sees (`ACataclysmEnemyController::
	 * ChooseTarget`), so a squad is alerted together (`docs/Proposal_War_Creatures.md`, "Sight, and where it matters";
	 * ruling Q10 of War creature squads slice S1, 2026-12-12).
	 *
	 * REBUILT AT MOST ONCE IN `SquadmatesRefreshSeconds`, and only when asked: a Horde wave's squad arrives over several
	 * frames, so a list made once would miss its late members, and a search of every War creature on every thinking
	 * pass of every creature would cost the square of a floor's creatures. A judgement of slice S1.
	 */
	const TArray<TWeakObjectPtr<ACataclysmWarCreatureCharacter>>& Squadmates() const;
	static constexpr float SquadmatesRefreshSeconds = 1.0f;

	// ---- The squad's formation and its leader's death: War creature squads slice S3a, 2026-12-13 ---------------------

	/** Which of War's six it is, by its class. `ECataclysmDungeonCreature::Gatekeeper` for none of them. */
	ECataclysmDungeonCreature SquadKind() const;

	/** Whether it leads its squad: a Centurion in a squad that is not a boss (the War floor's Champion is one). */
	bool IsSquadLeader() const;

	/** Its squad's living leader, itself when it leads; null when it has none. */
	ACataclysmWarCreatureCharacter* SquadLeader() const;

	/**
	 * WHERE ITS PLACE IN ITS SQUAD'S FORMATION IS, facing `Target`: false when the squad is in no formation (no living
	 * leader, no living Shieldbearer, ruling 9) or this creature has no place in it (a boss, or a creature of another
	 * side). Steps the squad's formation first, once per moment of world time, on the leader that keeps it. The height
	 * is its own.
	 */
	bool FormationPlaceFor(const AActor* Target, FVector& OutPlace);

	/** Whether its squad's leader fell less than `LeaderFallPauseSeconds` ago, so it starts no attack (ruling 8). */
	bool HoldsFireAfterItsLeaderFell() const;

	/** When its squad's leader died, in world seconds; below zero when it has not. Set by the leader's death. */
	float LeaderFellAtSeconds = -1.0f;

	/** The leader's record of its squad's formation, stepped by `FormationPlaceFor`. Read by tests. */
	bool bFormationActive = false;
	FVector2D FormationAnchor = FVector2D::ZeroVector;
	float FormationYawDegrees = 0.0f;
	float FormationSteppedAtSeconds = -1.0f;
	ECataclysmWarFormationShape FormationShape = ECataclysmWarFormationShape::Line;
	TWeakObjectPtr<const AActor> FormationTarget;
	TMap<TWeakObjectPtr<ACataclysmWarCreatureCharacter>, FVector2D> FormationOffsets;

	// ---- The leader's orders, slice S4a (2026-12-13) ---------------------------------------------------------------

	/** The leader's next order is due at this world time; below zero before its squad has formed on a target. */
	double NextOrderAtSeconds = -1.0;

	/** How many orders this leader has called, in all and of each kind. Read by tests. */
	int32 OrdersCalled = 0;
	int32 VolleysCalled = 0;
	int32 AdvancesCalled = 0;
	int32 HoldsCalled = 0;
	int32 FocusesCalled = 0;

	/** The minion its last Focus chose, and the ring drawn round it. Read by tests. */
	TWeakObjectPtr<AActor> LastFocusTarget;
	TWeakObjectPtr<ACataclysmTelegraphMarker> LastFocusRing;

	/** Where in `FCataclysmWarOrderRules::Rotation` its next call starts looking (slice S4b, F8). */
	int32 NextOrderInRotation = 0;

	/** The lane the last Advance it called drew, and where its line stood. Read by tests. */
	TWeakObjectPtr<ACataclysmTelegraphMarker> LastAdvanceMarker;
	FVector2D LastAdvanceLineAt = FVector2D::ZeroVector;

	/** Where the last Volley it called was drawn, and the circle drawn there. Read by tests. */
	FVector LastVolleyAt = FVector::ZeroVector;
	TWeakObjectPtr<ACataclysmTelegraphMarker> LastVolleyMarker;

	/** When it last asked for its order clip, in world seconds; below zero before it ever did. Read by tests. */
	float OrderClipAskedAtSeconds = -1.0f;

	/** The clip `OrderClipName` names, when the pack is installed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> OrderAnimation;

	/**
	 * AN ARCHER'S SHARE OF A VOLLEY: where it lands and when, set when its leader calls it. Below zero when it draws
	 * none. Each Archer lands its own share, so one killed during the warning adds nothing, and the leader's death does
	 * not stop it: a Volley already marked still lands (the coordinating session's ruling, 2026-12-13).
	 */
	FVector VolleyAt = FVector::ZeroVector;
	double VolleyLandsAtSeconds = -1.0;

	/**
	 * ITS VOLLEY'S ARROWS, SEEN FALLING (falling projectiles, part 2): `FCataclysmFallingArrow::SquadVolleyArrows` over
	 * the circle, from `ACataclysmProjectile::SecondsToFall` before it lands. One flag SHARED BY EVERY ARCHER OF THE
	 * VOLLEY, true until one of them drops the arrows: the first still living to reach that moment drops them all, so
	 * the arrows do not depend on which Archer, or the leader, is left. Null when it draws no Volley.
	 */
	TSharedPtr<bool> VolleyArrowsToDrop;

	/** The arrows this Archer dropped, while they fall. Let go when the Volley lands. Read by tests. */
	TArray<TWeakObjectPtr<ACataclysmProjectile>> VolleyArrowsFalling;

	/** How many blows its last share landed and how hard each was. Read by tests. */
	int32 LastVolleyBlows = 0;
	float LastVolleyBlowDamage = 0.0f;

	/** Whether it is drawing a Volley now, so it fires no ordinary arrow until it lands (ruled 2026-12-13). */
	bool DrawsAVolley() const;

	// ---- A ranged member's part in Focus, slice S4c (2026-12-13) ----------------------------------------------------

	/** The minion its leader's Focus told it to attack, and when that ends; below zero when it has none. */
	TWeakObjectPtr<AActor> FocusTarget;
	double FocusEndsAtSeconds = -1.0;

	/** The ring round the focused minion, kept by every member that obeys, so any of them alive moves and removes it. */
	TWeakObjectPtr<ACataclysmTelegraphMarker> FocusRing;

	/**
	 * The minion it is focused on, while the Focus lasts and the minion lives; null otherwise. Asked by
	 * `ACataclysmEnemyController::ChooseTarget` directly after the taunt (ruled 2026-12-13), so a taunt outranks it and
	 * it outranks everything else that creature would choose.
	 */
	AActor* FocusedTarget() const;

	/** Ends its Focus once it is due or its minion has died, taking the ring away; moves the ring otherwise. */
	void EndFocusIfDue();

	// ---- A Shieldbearer's part in Hold the line and Advance, slice S4b (2026-12-13) --------------------------------

	/** When its hold ends, in world seconds; below zero when it is not holding. */
	double HoldEndsAtSeconds = -1.0;

	/** Its crowd control resistance before the hold, put back when the hold ends. */
	float ResistanceBeforeHold = 0.0f;

	/** The ring drawn round it while it holds. Read by tests. */
	TWeakObjectPtr<ACataclysmTelegraphMarker> HoldRing;

	/** When it last asked for its hold clip, in world seconds; below zero before it ever did. Read by tests. */
	float HoldClipAskedAtSeconds = -1.0f;

	/** The clip `HoldClipName` names, when the pack is installed. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> HoldAnimation;

	/** Whether it holds the line now: crowd control resistance `HoldCrowdControlResistance` until `HoldEndsAtSeconds`. */
	bool HoldsTheLine() const;

	/** Begins its hold: raises its crowd control resistance, draws its ring and plays its clip. */
	void BeginHold(double NowSeconds);

	/** Ends its hold once it is due: puts its resistance back and takes its ring away. Called from `Tick`, and by tests. */
	void EndHoldIfDue();

	/**
	 * AN ADVANCE THE LINE IS TO LAND: when, the line's middle and facing when it was called, and the lane's width. Set
	 * on every Shieldbearer of the line, and landed by the first of them alive when it is due, which clears it on the
	 * others, so each target is struck once (F7). The leader's death does not stop it: an Advance already marked still
	 * lands, as a Volley does.
	 */
	double AdvanceLandsAtSeconds = -1.0;
	FVector2D AdvanceLineAt = FVector2D::ZeroVector;
	float AdvanceYawDegrees = 0.0f;
	float AdvanceWidthCm = 0.0f;
	TArray<TWeakObjectPtr<ACataclysmWarCreatureCharacter>> AdvanceLine;

	/** How many targets its last Advance struck, and how hard. Read by tests. */
	int32 LastAdvanceBlows = 0;
	float LastAdvanceBlowDamage = 0.0f;

	/**
	 * Lands the line's Advance once it is due: every enemy of its side in the lane is struck for
	 * `AdvanceShieldbearerHits` of this Shieldbearer's hits and pushed `AdvancePushCm` straight away from the line,
	 * through `UCataclysmSkillEffects::ApplyKnockbackFrom`, so every immunity to being moved applies. Then the squad's
	 * centre point steps `AdvanceStepCm` forward. A dead Shieldbearer lands nothing and leaves it to the others.
	 *
	 * @return how many targets it struck; zero when none was due
	 */
	int32 LandAdvanceIfDue();

	/**
	 * Lands its share of a Volley once it is due: every enemy of its side within `VolleyRadiusCm` of where it was drawn
	 * takes `VolleyArcherHits` of its own hits, as an area blow that is never a critical strike. A dead Archer lands
	 * nothing. Called from `Tick`, and by tests.
	 *
	 * @return how many blows landed; zero when none was due
	 */
	int32 LandVolleyIfDue();

	/**
	 * DROPS ITS VOLLEY'S ARROWS ONCE THEY ARE DUE TO FALL: at or after `ACataclysmProjectile::SecondsToFall` before the
	 * Volley lands, by a living Archer, once per Volley (`VolleyArrowsToDrop`). Called by `LandVolleyIfDue` before it
	 * reads whether the Volley has landed. Returns how many it dropped.
	 */
	int32 DropVolleyArrowsIfDue(double NowSeconds);

	/**
	 * The leader's record of its target standing still in front of the line (ruling 5, slice S3b), checked on each
	 * step of the formation by `FCataclysmWarFormationRules::UpdateStandingStill`. While `bTargetStandsStill`, the
	 * Legionaries and the Diver have no place, and fight as individuals: they close and use their Lunge and Dive by
	 * those abilities' own distance triggers (ruling 6). Read by tests.
	 */
	bool bTargetStandsStill = false;
	FVector2D TargetStillAt = FVector2D::ZeroVector;
	double TargetStillSinceSeconds = -1.0;

	virtual void HandleDeath() override;

protected:
	// ---- What a subclass names, in its constructor -------------------------------------------------------------------

	/**
	 * The clip it plays when its squad's order is called (slice S4a): the leader's as it calls one, an Archer's as it
	 * draws a Volley. Null for a creature with none.
	 */
	const TCHAR* OrderClipName = nullptr;

	/** The clip a Shieldbearer plays as it begins to hold the line (slice S4b). Null for a creature with none. */
	const TCHAR* HoldClipName = nullptr;

	/** Its share of a Volley, of an Advance, of a hold and of a Focus, each once it is due. */
	virtual void StepItsOwnRules() override;

	/** The order clip and the hold clip. */
	virtual void LoadItsOtherClips() override;

private:
	mutable TArray<TWeakObjectPtr<ACataclysmWarCreatureCharacter>> SquadmatesFound;
	mutable float SquadmatesFoundAt = -1.0f;
	mutable int32 SquadmatesFoundFor = INDEX_NONE;

	/** The floor the formation steps on, found once; null in a world with none, where it steps in a straight line. */
	TWeakObjectPtr<const class ACataclysmDungeonFloor> FormationFloor;
	bool bFormationFloorSought = false;

	/** On the leader: steps the squad's formation facing `Target`, once per moment of world time. */
	void StepFormation(const AActor* Target);

	/**
	 * The leader's order clock, stepped with its formation: when an order is due, calls the next in the rotation that
	 * can act now (slices S4a and S4b).
	 */
	void StepOrders(const AActor* Target, const TArray<ACataclysmWarCreatureCharacter*>& Archers,
					const TArray<ACataclysmWarCreatureCharacter*>& Shields,
					const TArray<ACataclysmWarCreatureCharacter*>& Ranged, double NowSeconds);

	/** The three orders, each called by `StepOrders`; each returns whether it was called. */
	bool CallVolley(const AActor* Target, const TArray<ACataclysmWarCreatureCharacter*>& Archers, double NowSeconds);
	bool CallAdvance(const TArray<ACataclysmWarCreatureCharacter*>& Shields, double NowSeconds);
	bool CallHold(const TArray<ACataclysmWarCreatureCharacter*>& Shields, double NowSeconds);
	bool CallFocus(const AActor* Target, const TArray<ACataclysmWarCreatureCharacter*>& Ranged, double NowSeconds);

	/** On the leader: moves the formation's centre point by `Offset`, unless that would cross off the floor. */
	void StepAnchorBy(const FVector2D& Offset);

	/** Plays `OrderAnimation` once, when the pack is installed, and notes that it asked. */
	void PlayOrderClip();
};
