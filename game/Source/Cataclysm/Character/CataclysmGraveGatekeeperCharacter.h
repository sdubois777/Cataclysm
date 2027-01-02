// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmAbominationBody.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "CataclysmGraveGatekeeperCharacter.generated.h"

/**
 * The Death Cataclysm's last boss: THE CURSED ABOMINATION IN ITS FULL FORM, in the Death arena, the graveyard. Until
 * 2027-01-01 it was the Gatekeeper, whose name its class and its row keep. Slice 3a of the Death boss,
 * `docs/Proposal_Death_Cataclysm_Boss.md`; the coordinating session accepted the plan on 2026-12-10.
 * `ACataclysmDungeonGameMode::CataclysmBossClassFor` gives it for the Death Cataclysm, as it gives the Psyker for the
 * Demonic. Every other Gatekeeper -- every boss floor's, War's arena's and the sandbox's -- is the parent, unchanged.
 *
 * ITS BODY, its two postures, its name and its movements are `ACataclysmAbominationBodyCharacter`'s, as the lair's are. IT
 * STANDS AS LARGE AS IT GETS and is as strong as the Gatekeeper was here: what was killed in the lairs shows on it and does
 * not make it stronger (the owner's yes of 2026-12-24 to "today's strength").
 *
 * WHAT IT CHANGES FROM THE GATEKEEPER:
 * - **Its phases change at 70% and 35%**, where the arena's headstones become active two and then three at once, so
 *   its 90%-less channel comes with them (the proposal's row 8, "The Grave"; the coordinating session, 2026-12-10).
 * - **Souls** (row 4): it starts with 2 and holds 0 to 4 (0 to 5 from ability level 2, below), and takes 15% less
 *   damage for each, a multiplier of its own beside the phase change's. Damage never removes one; only its Harvest
 *   moves them in this slice.
 * - **Its ability level**, `ContributedAbilityLevel`, one for every 5 contributions to its arena, up to 4: from level 1
 *   Soul Siphon lasts 5 s, from 2 it holds 5 Souls, from 3 a headstone raises a Risen every 6 s, and from 4 the Harvest
 *   comes every 18 s (the proposal's "What contributions raise"). Its Horde steps, `ContributedCreaturesPerCall`, make
 *   that many more headstones active at the start and raise the cap of Risen standing by as many.
 * - **The Harvest** (row 7), every 22 s from the start of the fight, in the place of the Gatekeeper's Soul Harvest ring:
 *   it runs to the bier with its 10 m reach marked from the first step, opens its chest and winds up for 3.1 s, pulling
 *   the player towards the bier and drawing
 *   every Risen to it, and drops its whole weight on everything within 10 m of the bier, its own Risen included. Every
 *   four Risen killed give it a Soul and no health; a blow that strikes no player and kills fewer than four costs it one,
 *   and it lies for 2.5 s before it gets up.
 * - **No Call the Damned**: the arena's Risen replace its Imps.
 * - **Sweep and Throw** (rows 1 and 2), in the places of Dread Cleave and Soulfall: a half circle 4.7 m out at 300% every
 *   3 s, warned 1.5 s, and, once it has risen, three circles of 3 m in a row on the player at 300% every 10 s, warned
 *   1.1 s, each left as open-grave ground for 10 s. Nobody gets up from what it throws here. `FCataclysmDeathBossAttacks`
 *   holds the figures.
 * - **Grave Grasp** (row 3, slice 3e): every 8 s while the player is further than 8 m, a lane 3 m wide marked for 1.1 s
 *   from it to the yard's wall, fixed as it is drawn; it rams an arm into the ground and a hand runs that lane at 15 m a
 *   second. The first player it
 *   reaches takes 150% and is dragged to 3 m in front of it; the player's minions it passes take the 150% and do not
 *   stop it. An area blow, so it is not evaded: a player avoids it by leaving the lane.
 * - **The Reaping** (row 9): at 15% of its health and every 20 s after, it runs to the mausoleum's steps, lights the
 *   doorway for 3.1 s while it pulls the player towards the steps, then strikes everything within 23 m of them once a
 *   Soul it held as it began, 2.7 s apart, beating both arms on them, and runs back to the bier to stand 2.5 s. A blow that strikes no player
 *   costs it a Soul. Ahead of a Harvest due at the same time (R1).
 *
 * The figures and the arithmetic with no world are `FCataclysmGraveHarvest` and `FCataclysmDeathBossAttacks`. The game mode gives it the bier (`SetTheBier`) and holds the Risen raising while the
 * Harvest winds up (`IsHarvestWindingUp`).
 */
UCLASS()
class CATACLYSM_API ACataclysmGraveGatekeeperCharacter : public ACataclysmAbominationBodyCharacter
{
	GENERATED_BODY()

public:
	ACataclysmGraveGatekeeperCharacter();

	/** The Gatekeeper's, and it listens for its own blows on the player: each knocks a Soul shard out of them. */
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Lets the Risen it is drawing go, so none is left unable to walk, and destroys its Soul shards. */
	virtual void HandleDeath() override;

	/** The Gatekeeper's, with the Harvest in the place of Soul Harvest and Call the Damned never chosen. */
	virtual TArray<FCataclysmEnemyAbility> EnemyAbilities() const override;
	virtual void BeginEnemyAbilityWindUp(int32 Index, AActor* Target) override;
	virtual void UseEnemyAbility(int32 Index, AActor* Target, const FVector& AimedAt) override;

	/** Its own share of a blow: the phase change's, times its Souls' (`FCataclysmGraveHarvest::DamageTakenShare`). */
	virtual float DamageTakenShareFromItsOwnMechanics() const override;

	/**
	 * The Gatekeeper's alone. Nothing of the Death boss's own makes it a creature that takes no hostile action: that would
	 * pause its modifier rows (Soul Tether, Funeral Pyre and the others). Its Harvest, the stand after a missed Harvest,
	 * Soul Siphon and the Reaping are `IsChannellingItsOwnAttack` instead (ruled 2026-12-10).
	 */
	virtual bool TakesNoHostileAction() const override;

	/**
	 * True while it channels Soul Siphon, while it harvests, while it stands after a missed Harvest, and through the whole
	 * Reaping and its stand (R5): its brain stands it still and starts nothing new. It is NOT `TakesNoHostileAction`,
	 * which would pause its modifier rows; the coordinating session ruled on 2026-12-10 that the Harvest and the stand
	 * behave as the Siphon does.
	 */
	virtual bool IsChannellingItsOwnAttack() const override
	{
		return bSiphoning || bReaping || bHarvesting || IsStandingAfterAMiss() || Super::IsChannellingItsOwnAttack();
	}

	/** The Sweep's 4.7 m, not the Gatekeeper's 2. */
	virtual float AttackReachCm() const override { return FCataclysmDeathBossAttacks::CleaveRadiusCm; }

	/** The Grave's channel: `FCataclysmDeathBossAttacks::GraveChannelSeconds`, 2.9, where every other creature's is 2. */
	virtual float PhaseChangeLengthSeconds() const override { return FCataclysmDeathBossAttacks::GraveChannelSeconds; }

	/** Grave Grasp's place in its abilities: after the Gatekeeper's four, so every one of theirs keeps its index. */
	static constexpr int32 GraveGraspAbility = DreadCleaveAbility + 1;

	/**
	 * WHAT GRAVE GRASP'S BLOW IS, as gameplay tags: the Throw's. An area, so it is not evaded, as the Sweep's and
	 * the Throw's are not (G7, ruled 2026-12-10); and ranged, so a defence against melee does not stop it.
	 */
	static const TCHAR* GraveGraspTags;

	/** Fixes Grave Grasp's lane from where it stands through `Aim` to the yard's wall, and draws it. Public for tests. */
	void MarkTheGrasp(const FVector& Aim);

	/** Sends the hand down the lane now fixed: what its ability does as the wind-up ends. Public for tests. */
	void ReleaseTheGrasp();

	/**
	 * Moves the hand `DeltaSeconds` along its lane at 15 m a second, and lands the Grasp on what it passed: each of the
	 * player's minions once, and the first player, which it drags and stops at. What its `Tick` does; public for tests.
	 */
	void StepTheGrasp(float DeltaSeconds);

	/** The lane now fixed, from its start at the boss's feet to its end at the wall. Read by tests. */
	bool HasAGraspLane() const { return bGraspLaneFixed; }
	FVector GraspLaneStart() const { return GraspFrom; }
	FVector GraspLaneEndPoint() const { return GraspTo; }

	/** The lane's marker now drawn, if any, and the hand now running, if any. Read by tests. */
	class ACataclysmTelegraphMarker* GraspLaneMarker() const;
	class ACataclysmGraveGraspHand* GraspHand() const;

	/** Whether the hand is running; where it has reached; and what the last Grasp did. Read by tests and its log line. */
	bool IsTheHandRunning() const { return bHandRunning; }
	FVector HandReached() const { return HandAt; }
	bool LastGraspCaughtThePlayer() const { return bLastGraspCaught; }
	FVector LastGraspCaughtAt() const { return LastGraspCatch; }

	/**
	 * SOUL SIPHON'S PLACE IN ITS ABILITIES: LAST, AFTER GRAVE GRASP, so that no index War's Gatekeeper shares moves. BUT
	 * TRIED FIRST (`AbilityChosenFirst`): whenever it is ready and the player is within its 14 m, ahead of the Throw, the
	 * Sweep and Grave Grasp, and still never while a Harvest is due. The coordinating session's ruling of 2026-12-10,
	 * replacing a judgement that it was the lowest priority: at that priority a boss walking at the player cast it 0
	 * times in 60 s (the cadence test), where the design says "Every 18 s".
	 */
	static constexpr int32 GraveSoulSiphonAbility = GraveGraspAbility + 1;

	/** Soul Siphon, tried before its other abilities' order. */
	virtual int32 AbilityChosenFirst() const override { return GraveSoulSiphonAbility; }

	/**
	 * THE REAPING'S PLACE IN ITS ABILITIES: LAST, AFTER SOUL SIPHON, so that no index another row uses moves. Chosen only
	 * while it is due, and then nothing else is (R1: ahead of a Harvest due at the same time, which waits until the
	 * Reaping's stand ends). Its wind-up is the run there and the light; its blows, the run back and the stand follow in its
	 * `Tick` (`StepTheReaping`).
	 */
	static constexpr int32 GraveReapingAbility = GraveSoulSiphonAbility + 1;

	/** WHAT A REAPING BLOW IS, as gameplay tags: an area, so it is not evaded; and ranged, so a melee defence does not stop it. */
	static const TCHAR* ReapingTags;

	/** Its health now as a share of its maximum; 1 with no maximum yet. */
	float HealthShareNow() const;

	/** Whether a Reaping is due now: the bier known, at or below 15% of its health, its clock come round, none under way. */
	bool IsReapingDue(float NowSeconds) const;

	/**
	 * Begins a Reaping now: the run to the steps, the light, the blows, the run back and the stand follow in `Tick`.
	 * Fixes the blows from its Souls now. The next is counted from this one's start (R2). Public for tests.
	 */
	void BeginTheReaping();

	/** The Reaping for `DeltaSeconds`, at world time `NowSeconds`. What its `Tick` does; public for tests. */
	void StepTheReaping(float NowSeconds, float DeltaSeconds);

	/** Whether a Reaping is under way, from its start to the end of its stand. */
	bool IsReaping() const { return bReaping; }
	/** Where it stands for the Reaping and what the 23 m is measured from: the bier plus 15 m towards the mausoleum (R6). */
	FVector ReapingPlace() const;
	/** When the next Reaping may begin, in world seconds; 0 until the first has begun. */
	float NextReapingAtSeconds() const { return NextReapingAt; }
	/** The blows this Reaping strikes, fixed as it began, and the blows landed so far. Read by tests. */
	int32 ReapingBlowsToStrike() const { return ReapingBlows; }
	int32 ReapingBlowsLanded() const { return ReapingBlowsDone; }
	/** The blows of this Reaping that struck a player. Read by tests and its log line. */
	int32 ReapingBlowsThatStruckThePlayer() const { return ReapingHits; }
	/** The doorway drawn now and the 23 m reach marked now, if any. Read by tests. */
	class ACataclysmDeviceWire* ReapingDoorway() const;
	class ACataclysmTelegraphMarker* ReapingReachMarker() const;
	/** Whether the pull is on: from the light to the last blow. Read by tests. */
	bool IsReapingPulling() const;

	/**
	 * WHAT SOUL SIPHON'S BLOWS ARE, as gameplay tags: an area, so they are not evaded (ruled 2026-12-10), though Ever
	 * Moving still rolls for each one at half the player's evasion while they move; and ranged, as Soulfall's.
	 */
	static const TCHAR* SoulSiphonTags;

	/**
	 * Aims Soul Siphon at `Target`: fixes whom it follows and its first facing, stops its walking, draws the cone and opens
	 * its chest. What its wind-up does; public for tests.
	 */
	void AimTheSiphon(AActor* Target);
	/** Begins the channel now: what its ability does as the wind-up ends. Public for tests. */
	void BeginTheSiphon();
	/**
	 * The channel for `DeltaSeconds`: the turn after its target, the time the target stands in the cone, the thread, a
	 * blow on each half second, and the end. What its `Tick` does; public for tests.
	 */
	void StepTheSiphon(float DeltaSeconds);
	/** Whether the cone is aimed (from the wind-up's start) and whether the channel is running. Read by tests. */
	bool IsSiphonAimed() const { return bSiphonAimed; }
	bool IsSiphoning() const { return bSiphoning; }
	/** The way the cone points now, along the floor. Read by tests. */
	FVector SiphonFacing() const { return SiphonDirection; }
	/** The seconds the cone has held its target this channel, and the blows it has landed on a player. Read by tests. */
	float SiphonHeldSeconds() const { return SiphonHeld; }
	int32 SiphonBlowsOnThePlayer() const { return SiphonPlayerBlows; }
	/** The cone drawn now, if any. Read by tests. The thread to the one it holds is `ThreadsRunTo`. */
	class ACataclysmTelegraphMarker* SiphonCone() const;
	/**
	 * The effect drawn from it along the cone while it channels, turned with the cone; null outside the channel. The
	 * owner's ruling of 2026-12-12: "give it an actual visual effect if possible". Read by tests.
	 */
	class ACataclysmSplineEffect* SiphonStream() const;
	/** What the last channel did. Read by tests and its log line. */
	float LastSiphonHeldSeconds() const { return LastSiphonHeld; }
	bool LastSiphonGainedASoul() const { return bLastSiphonGainedASoul; }

	/**
	 * WHAT THE THROW'S BURST IS, as gameplay tags: an area, so it is not evaded (as Dread Cleave's is not), and ranged, so
	 * a defence against melee does not stop it. Not the Gatekeeper's `SoulfallTags`, which name a thrown shot.
	 */
	static const TCHAR* DeathSoulfallTags;

	/** Fixes the Throw's row on `Aim` and draws its three circles. What its wind-up does; public for tests. */
	void MarkTheSoulfall(const FVector& Aim);

	/** Lands the Throw now: one blow to each body in any circle, then three patches of open-grave ground. Public for tests. */
	void StrikeWithSoulfall();

	/** The row now fixed, middle first; empty when none is. Read by tests. */
	const TArray<FVector>& SoulfallRow() const { return Row; }

	/** The circles now drawn, and the ground the last Throw left. Read by tests. */
	TArray<class ACataclysmTelegraphMarker*> SoulfallMarkers() const;
	TArray<class ACataclysmGroundZone*> LastSoulfallGround() const;

	/** Its phase changes: at 70% and at 35% of its health. */
	static constexpr float GraveSecondPhaseHealthFraction = 0.70f;
	static constexpr float GraveThirdPhaseHealthFraction = 0.35f;

	/** The Souls it holds now. */
	int32 SoulsHeld() const { return Souls; }

	/**
	 * Sets its Souls, one lit face at its front for each, held to 0 to its most at its ability level (`FCataclysmGraveHarvest::MostSoulsAt`): a load's, and a
	 * test's. A load gives the arena's contributions, and so the level, before it puts the Souls back.
	 */
	void SetSouls(int32 InSouls);

	/** Where its Harvest is cast from and reaches round: the bier, the yard's centre. Given by the game mode. */
	void SetTheBier(const FVector& InBier);
	bool HasTheBier() const { return bHasBier; }
	FVector TheBier() const { return Bier; }

	/** When the next Harvest is due, in world seconds; below nought until the fight's first beat starts the clock. */
	float NextHarvestAtSeconds() const { return NextHarvestAt; }
	/** Puts the next Harvest off until `Seconds`, world time: a test's, to run its brain with no Harvest due. */
	void PutOffTheHarvestUntil(float Seconds) { NextHarvestAt = Seconds; }

	/** Whether a Harvest is due now: the bier known, the clock started and come round, and none under way. */
	bool IsHarvestDue(float NowSeconds) const;

	/**
	 * Begins a Harvest now: the run to the bier, its reach marked from the first step, then the wind-up. What its ability's wind-up does; public so a test can
	 * begin one without a brain. The next is counted from this one's start.
	 */
	void BeginTheHarvest();

	/** Lands the Harvest's blow now, once a Harvest: what its ability does as the wind-up ends. Public for tests. */
	void StrikeWithTheHarvest();

	/** Whether a Harvest is under way, from its start to its blow. */
	bool IsHarvesting() const { return bHarvesting; }

	/** Whether the Harvest is at the bier and winding up: the pull, the draw, and no Risen raised. */
	bool IsHarvestWindingUp() const;

	static constexpr float GlowAfterAMiss = 0.25f;
	/** Whether it lies after a missed Harvest. */
	bool IsStandingAfterAMiss() const;

	/** What the last blow did, read by tests and its log line. */
	int32 LastHarvestRisenKilled() const { return LastRisenKilled; }
	bool LastHarvestStruckThePlayer() const { return bLastStruckThePlayer; }

	/**
	 * A SOUL SHARD FOR EACH OF ITS OWN BLOWS THAT LANDS ON A PLAYER: the proposal's row 5, slice 3b. A blow is counted
	 * when its notice names this boss as the attacker and a player character as the target, and it was neither evaded nor
	 * a damage-over-time tick (J1, ruled 2026-12-10). So EVERY direct blow of this boss's knocks a shard out -- the
	 * Sweep, the Throw and the Harvest's blow today, and any attack added later unless it is excluded here -- and
	 * the burn of the Throw's ground and the Risen's blows knock none out. One shard a blow (J2).
	 *
	 * RECORDED WHEN THE BLOW IS ANNOUNCED AND KNOCKED OUT ON ITS NEXT FRAME (`KnockOutPendingShards`), so no actor is
	 * spawned while the damage pipeline is still running.
	 */
	void NoteABlowOnThePlayer(const struct FCataclysmHitNotice& Notice);

	/** Knocks out the shards its blows since the last frame earned. What its `Tick` does first; public for tests. */
	void KnockOutPendingShards();

	/** How many shards its blows have earned and not yet knocked out. Read by tests. */
	int32 PendingShards() const { return ShardsOwed.Num(); }

	/** Whether a shard may not land at `Place`: on an open grave (a ground zone) or on a headstone. */
	bool IsShardLandingBlocked(const FVector& Place) const;

	/** The marker of the Harvest's reach now showing, if any. Read by tests. */
	class ACataclysmTelegraphMarker* HarvestReachMarker() const { return ReachMarker.Get(); }

protected:
	virtual bool NoAttackOfItsRuns() const override
	{
		return !bHarvesting && !bReaping && !bSiphoning && !bSiphonAimed && Super::NoAttackOfItsRuns();
	}
	/** Dull for as long as it lies after a missed Harvest. */
	virtual float GlowWanted() const override { return IsStandingAfterAMiss() ? GlowAfterAMiss : Super::GlowWanted(); }

private:
	/** The run to the bier, the pull and the draw for the time since the last frame; the blow when the wind-up ends. */
	void StepTheHarvest(float NowSeconds, float DeltaSeconds);

	/** Lets every Risen it drew walk and attack again. */
	void LetTheRisenGo();

	/** Gives it back its own walking. */
	void WalkAgain();

	int32 Souls = 2;

	FVector Bier = FVector::ZeroVector;
	bool bHasBier = false;

	float NextHarvestAt = -1.0f;
	bool bHarvesting = false;
	bool bStruck = false;
	float HarvestBeganAt = 0.0f;
	/** What slides to the bier while it winds up there. */
	TWeakObjectPtr<class UNiagaraComponent> Pulled;
	/** Whether this Harvest's fall has started. */
	bool bHarvestFallStarted = false;
	FVector HarvestFrom = FVector::ZeroVector;
	float StandUntil = -1.0f;

	int32 LastRisenKilled = 0;
	bool bLastStruckThePlayer = false;

	TWeakObjectPtr<class ACataclysmTelegraphMarker> ReachMarker;

	/** Where each player its blows struck since the last frame stood, one entry a blow. */
	TArray<FVector> ShardsOwed;

	/** Its binding to the world's hit announcements. */
	FDelegateHandle BlowHandle;

	/** Destroys every Soul shard of its own. */
	void DestroyItsShards();

	/** Takes the Throw's circles away. */
	void ClearTheSoulfallMarkers();

	/** The Throw's row, its circles, and the ground the last one left. */
	TArray<FVector> Row;
	TArray<TWeakObjectPtr<class ACataclysmTelegraphMarker>> RowMarkers;
	TArray<TWeakObjectPtr<class ACataclysmGroundZone>> RowGround;
	TArray<TWeakObjectPtr<class ACataclysmGraveRisenCharacter>> DrawnRisen;

	/** Takes Grave Grasp's lane marker and its hand away, and stops the hand. */
	void ClearTheGrasp();

	/** Grave Grasp's lane, fixed as it is marked; the hand on it; and what it has struck this run. */
	FVector GraspFrom = FVector::ZeroVector;
	FVector GraspTo = FVector::ZeroVector;
	bool bGraspLaneFixed = false;
	FVector HandAt = FVector::ZeroVector;
	/** How far along the lane hands have broken out. */
	double HandsOutToCm = 0.0;
	bool bHandRunning = false;
	TArray<TWeakObjectPtr<AActor>> GraspStruck;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> GraspMarker;
	TWeakObjectPtr<class ACataclysmGraveGraspHand> Hand;
	bool bLastGraspCaught = false;
	FVector LastGraspCatch = FVector::ZeroVector;

	/** Ends the channel: a Soul if it held its target long enough and `bCompleted`, then the cone and thread taken away. */
	void EndTheSiphon(bool bCompleted);
	/** Takes Soul Siphon's cone, stream and thread away. */
	void ClearTheSiphon();
	/** Soul Siphon's target, facing and clock, and what this channel has done. */
	TWeakObjectPtr<AActor> SiphonTarget;
	FVector SiphonDirection = FVector::ForwardVector;
	bool bSiphonAimed = false;
	bool bSiphoning = false;
	float SiphonBeganAt = 0.0f;
	float NextSiphonBlowAt = 0.0f;
	float SiphonHeld = 0.0f;
	int32 SiphonPlayerBlows = 0;
	float LastSiphonHeld = 0.0f;
	bool bLastSiphonGainedASoul = false;
	/** True only while its own blows land, so `NoteABlowOnThePlayer` knocks out no shard for them (ruled 2026-12-10). */
	bool bSiphonBlowLanding = false;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> SiphonMarker;
	TWeakObjectPtr<class ACataclysmSplineEffect> Stream;
	/** When each body now in the cone came into it, in world seconds; forgotten the frame it leaves. */
	TMap<TWeakObjectPtr<AActor>, float> SiphonEnteredAt;

	/** Lands the Reaping's next blow now. */
	void StrikeWithTheReaping();
	/** Takes the doorway and the reach marker away. */
	void ClearTheReaping();
	/** The Reaping's clock and what it has done. 0 means due as soon as its health is low enough (R7). */
	float NextReapingAt = 0.0f;
	bool bReaping = false;
	float ReapingBeganAt = 0.0f;
	FVector ReapingFrom = FVector::ZeroVector;
	/** How long its run there takes, and its run back: known as each begins. */
	float ReapingOutSeconds = 0.0f;
	float ReapingBackSeconds = 0.0f;
	bool bReapingRunsBack = false;
	bool bReapingOnTheBier = false;
	int32 ReapingBlows = 0;
	int32 ReapingBlowsDone = 0;
	/** How many of its blows' beats have started. */
	int32 ReapingSwingsStarted = 0;
	int32 ReapingHits = 0;
	bool bReapingArrived = false;
	/** True while its blow lands; with `bReapingShardGiven`, one shard a Reaping (R3). */
	bool bReapingBlowLanding = false;
	bool bReapingShardGiven = false;
	TWeakObjectPtr<class ACataclysmDeviceWire> Doorway;
	TWeakObjectPtr<class ACataclysmTelegraphMarker> ReapingMarker;
};
