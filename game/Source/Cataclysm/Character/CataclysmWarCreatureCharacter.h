// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmWarFormation.h"
#include "CataclysmWarCreatureCharacter.generated.h"

class ACataclysmProjectile;
class ACataclysmTelegraphMarker;
class UAnimSequence;

/**
 * What every War creature shares: a Paragon hero's body worn in a chosen skin, its idle and jog, its ordinary swing
 * clips played in turn, its four hit reactions, its deaths, and an ability clip lined up so its blow falls as the
 * wind-up ends. Slice 1a of the War creatures plan, 2026-12-10 (`docs/Proposal_War_Creatures.md`, merged in #3194).
 *
 * WHY A BASE CLASS. Each creature dressed before this one carries its own copy of the same body, loop, one-shot and
 * wind-up code -- the Lich's is about 250 lines of its 563 -- and War has six creatures to dress. Each War creature
 * names its art and its abilities; this class does the rest. Later War slices (squads, formation, the leader's orders)
 * hang off this class too.
 *
 * WHAT A SUBCLASS SETS IN ITS CONSTRUCTOR: `CreatureLabel`, `BodyMeshPath` (the skin), `AnimationFolder`, the clip
 * names, `SwingStrikeSeconds` (one per swing clip), `AbilityClipNames` and `AbilityReleaseSeconds` (one of each per
 * entry of `EnemyAbilities`, in its order), the capsule, and `SetHitReactionClipsIn` after the folder. WHAT IT
 * OVERRIDES: `EnemyAbilities`, `UseEnemyAbility`, and `AttackTarget` when its ordinary attack is a swing
 * (`PlaySwingAt`) rather than an ability.
 *
 * AN ABILITY WHOSE MARKER IS NOT THE ONE ITS BRAIN WOULD DRAW (slice 1b, 2026-12-10): the Diver's dive marks where it
 * will land and the Centurion's return marks its sword, neither of which `ACataclysmEnemyController::AimPointFor`
 * knows. Such an ability sets `bDrawsNoMarker`, draws its own circle in `BeginEnemyAbilityWindUp` and hands it to
 * `MarkUntilTheStrike`, as the Psyker draws Hurled Ruin's; this class takes the circle away when the wind-up is given
 * up, and the subclass takes it away when its blow lands (`DismissOwnMarkers`).
 *
 * THE ART IS A PARAGON PACK, only in the main checkout (gitignored, as every pack is). Without it `ResolveBody` keeps
 * the placeholder cylinder and every rule still runs; the tests that check the body report a skipped half.
 * Every Paragon hero's hit reactions are ADDITIVE (`AAT_LocalSpaceBase` in each `.uasset`, read 2026-12-10), so the
 * body plays through `UCataclysmCreatureAnimInstance`, as the Succubus's does.
 */
UCLASS(Abstract)
class CATACLYSM_API ACataclysmWarCreatureCharacter : public ACataclysmEnemyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmWarCreatureCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual bool IsPlayingAOneShot() const override;
	virtual float PlayFlinchClip(UAnimSequence* Clip) override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;

	/** Loads the skin and the clips; false, keeping the placeholder cylinder, when the pack is not installed. */
	bool ResolveBody(bool bIncludeAnimation = true);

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

	/** Above this it is moving and jogs, below it it stands and idles. The Hellhound's figure, for its reason. */
	static constexpr float MovingThresholdCmPerSecond = 10.0f;

	/** Play rate floor and ceiling, the figures every creature clamps to. */
	static constexpr float MinimumPlayRate = 0.2f;
	static constexpr float MaximumPlayRate = 2.5f;

	// ---- What it last did, for the tests ----------------------------------------------------------------------------

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> IdleAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> JogAnimation;

	/** Its ordinary swings, played in turn. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<UAnimSequence>> SwingAnimations;

	/** One clip per entry of `EnemyAbilities`, in its order; a null entry for an ability with no clip. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TArray<TObjectPtr<UAnimSequence>> AbilityAnimations;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> CurrentLoopingAnimation;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	TObjectPtr<UAnimSequence> LastPlayedAnimation;

	/** The rate the last one-shot played at; 0 when none played, which is every one-shot without the art. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float LastPlayedRate = 0.0f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float OneShotEndsAtSeconds = 0.0f;

	/** The ability whose clip waits to start, so its release lines up with the wind-up's end; -1 for none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 PendingWindUpAbility = -1;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	float WindUpBeganAtSeconds = 0.0f;

	/** Which swing plays next. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Enemy")
	int32 NextSwing = 0;

	/** The clip, release time and wind-up of an ability; a null clip for none. */
	UAnimSequence* ClipFor(int32 Index, float& OutReleaseSeconds, float& OutWindUpSeconds) const;

	/** What it is wearing: `BodyMeshPath`. For the tests and the log. */
	const TCHAR* GetBodyMeshPath() const { return BodyMeshPath; }

	/** When the swing `SwingIndex` connects, in seconds into its clip at its authored speed; zero for NOT MEASURED. */
	float StrikeSecondsOfSwing(int32 SwingIndex) const;

	/** The circles it drew itself for the wind-up under way and has not yet taken away. For the tests. */
	TArray<TWeakObjectPtr<ACataclysmTelegraphMarker>> OwnMarkers;

	/** The ability those circles warn of; INDEX_NONE when there are none. */
	int32 OwnMarkersAbility = INDEX_NONE;

	/** Where an actor's feet are: its location, lowered by its capsule's half height when it has one. */
	static FVector FeetOf(const AActor* Actor);

protected:
	// ---- What a subclass names, in its constructor -------------------------------------------------------------------

	/** For log lines: "Shieldbearer", "Archer". */
	const TCHAR* CreatureLabel = TEXT("War creature");

	/** The skin: a skeletal mesh of the hero's own skeleton. Every Paragon skin is a mesh of its own. */
	const TCHAR* BodyMeshPath = nullptr;

	/** The hero's animation folder, which `ClipPathIn` joins to each clip name. */
	const TCHAR* AnimationFolder = nullptr;

	/**
	 * The clip it plays when its squad's order is called (slice S4a): the leader's as it calls one, an Archer's as it
	 * draws a Volley. Null for a creature with none.
	 */
	const TCHAR* OrderClipName = nullptr;

	/** The clip a Shieldbearer plays as it begins to hold the line (slice S4b). Null for a creature with none. */
	const TCHAR* HoldClipName = nullptr;

	const TCHAR* IdleClipName = nullptr;
	const TCHAR* JogClipName = nullptr;
	TArray<const TCHAR*> SwingClipNames;
	TArray<const TCHAR*> DeathClipNames;

	/**
	 * When each swing of `SwingClipNames` connects, in seconds into its clip at its authored speed, in the same order:
	 * measured by `tools/measure_attack_impact.py`'s three rules (`game/docs/enemy-source-assets.md`, "War's measured
	 * strikes"). A missing entry, or zero, is NOT MEASURED, and that swing's blow lands at once (issue #783).
	 */
	TArray<float> SwingStrikeSeconds;

	/** One per entry of `EnemyAbilities`, in its order; nullptr for an ability with no clip. */
	TArray<const TCHAR*> AbilityClipNames;

	/** When each ability clip releases its blow, in seconds into the clip at its authored speed. */
	TArray<float> AbilityReleaseSeconds;

	/** Half the capsule's height: the mesh is dropped by this so its feet stand on the capsule's bottom. */
	float CapsuleHalfHeightCm = 90.4f;

	// ---- What a subclass calls ---------------------------------------------------------------------------------------

	/**
	 * The ordinary attack as a swing: the next swing clip, fitted inside the attack interval, and the blow dealt to
	 * `Target` when that clip strikes (`StrikeWhenTheSwingConnects`), at its own `SwingStrikeSeconds` divided by the
	 * rate it plays at. A swing NOT MEASURED lands at once, as the Hellhound's and the Wraith's do until their clips are
	 * read.
	 */
	void PlaySwingAt(AActor* Target);

	/** Keeps `Marker`, a circle this creature drew for `Ability`'s wind-up, until the blow lands or the wind-up ends. */
	void MarkUntilTheStrike(int32 Ability, ACataclysmTelegraphMarker* Marker);

	/** Takes away every circle it drew itself. Called by a subclass as its blow lands. */
	void DismissOwnMarkers();

	/** Plays a clip once over the loop, never slower than authored, faster only to fit `HoldSeconds`; its length. */
	float PlayOneShot(UAnimSequence* Animation, float HoldSeconds = 0.0f);

	/** Plays a clip once at exactly `Rate`; its length at that rate. */
	float PlayOneShotAtRate(UAnimSequence* Animation, float Rate);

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

	void UpdateLoopingAnimation();
	void StartPendingWindUpClip();
	void DropAbandonedOwnMarkers();
};
