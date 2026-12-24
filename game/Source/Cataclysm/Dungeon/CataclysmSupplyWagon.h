// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Dungeon/CataclysmFloorWay.h"
#include "GameFramework/Actor.h"
#include "CataclysmSupplyWagon.generated.h"

class ACataclysmDungeonFloor;
class UCataclysmSupplyWagonLook;
struct FCataclysmDamageResult;

/**
 * Supply Lines' wagon as something that can be struck, on the player's side. It has no look of its own:
 * `ACataclysmSupplyWagon` draws the wagon, whole and wrecked.
 *
 * THE PLAYER AND WHAT THEY COMMAND WALK THROUGH IT, as they walk through each other, and a creature does not.
 */
UCLASS()
class CATACLYSM_API ACataclysmSupplyWagonCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()

public:
	ACataclysmSupplyWagonCharacter();

	/** How wide and how tall what can be struck is, in centimetres: half the wagon's 1.8 m of width. */
	static constexpr float RadiusCm = 90.0f;

	/** One blow takes at most this share of its health, so that no single blow ends a dungeon. The coordinating session. */
	static constexpr float MostShareOfOneBlow = 0.1f;

	/** Where nobody can hurt it nobody goes for it either: issues #2996 and #3029. */
	virtual bool IsNeverATarget() const override { return bCannotBeHurt || Super::IsNeverATarget(); }

	/**
	 * ONLY ITS OWN WALK MOVES IT: no push, pull, drag, knockdown or exchange of places, from either side, and it does not
	 * count as a moved enemy. Its walk is `ACataclysmSupplyWagon`'s and asks nobody. The coordinating session, 2026-12-23.
	 */
	virtual bool NothingMovesIt() const override { return true; }

	/** Whether nobody can hurt it now: before a floor's boss, in an arena and once it is delivered. */
	void SetSafe(bool bSafe);

	/**
	 * WHAT ONE BLOW TAKES FROM A WAGON, called for every blow on anybody and touching none but a wagon's: at most
	 * `MostShareOfOneBlow` of its maximum, and nothing unless a monster struck it. Damage over time, the floor's own
	 * dangers and the player's side take nothing from it.
	 */
	static void LimitABlow(const AActor* Struck, const AActor* By, bool bIsDamageOverTime, float MaxHealth,
						   FCataclysmDamageResult& Resolved);
};

/** What Supply Lines' wagon is doing. */
UENUM(BlueprintType)
enum class ECataclysmWagonState : uint8
{
	/** It rolls towards the way out, because the player is with it. */
	Rolling,

	/** It stands, because the player is not near it. */
	WaitsForThePlayer,

	/** The player is near it and something stands in its way. */
	Blocked,

	/** A section's barrier on its way is shut. */
	WaitsForABarrier,

	/** It stands before the room of the floor's boss until that boss is dead. Nobody can hurt it there. */
	WaitsForTheBoss,

	/** It stands at the end of its way, beside the stairs. */
	AtTheWayOut,

	/** The last floor's: it has been brought to the end of the dungeon. */
	Delivered,

	/** An arena's: it stands at the edge, goes nowhere, and nobody can hurt it. */
	StandsAside,

	/** It was destroyed. */
	Destroyed
};

/**
 * Supply Lines on one floor: a wagon that rolls to the way out while the player is with it.
 *
 * THE ROW: "A supply cart must be escorted to the end of the dungeon. If the cart is destroyed, you lose." The figures are
 * the coordinating session's of 2026-12-23; each stands beside its constant.
 *
 * WHO DOES WHAT. `ACataclysmDungeonGameMode` places it, carries its health from floor to floor, seals the stairs until it is
 * there, gives the reward and ends the dungeon. This actor moves it, draws it and knows what holds it up.
 *
 * IT TICKS, and its tick only calls `Step`, which a test calls itself: an automation test's world never ticks.
 */
UCLASS()
class CATACLYSM_API ACataclysmSupplyWagon : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSupplyWagon();

	/** 2.5 m a second: slower than the player walks, so nobody has to run after it. */
	static constexpr float RollCmPerSecond = 250.0f;

	/** It rolls while the player is within 12 m of it. */
	static constexpr float EscortWithinCm = 1200.0f;

	/** The stairs open once it is within 12 m of the end of its way. */
	static constexpr float AtTheWayOutWithinCm = 1200.0f;

	/**
	 * Held up for ten seconds with the player beside it and no barrier in its way, it is set to the next free place of its
	 * way. SHUT STAIRS MAY NEVER HOLD THE PLAYER: the coordinating session, 2026-12-23.
	 */
	static constexpr float HeldUpAtMostSeconds = 10.0f;

	/** It gets this share of its health back between two floors. */
	static constexpr float MendsBetweenFloors = 0.25f;

	/** Its health is what this many ordinary enemies of the floor deal in this many seconds. */
	static constexpr float OrdinaryEnemies = 3.0f;
	static constexpr float SecondsTheyNeed = 20.0f;

	/** Half its length, and how far before the boss's room, or before a boss that has no room, it stops. */
	static constexpr float HalfLengthCm = 175.0f;
	static constexpr float BeforeABossWithNoRoomCm = 2000.0f;

	/**
	 * Puts it `AlongCm` of `InWay`. `InBossRoomBeginsCm` is how far along the way the boss's room begins, or a negative
	 * number on a floor without one. `bInAside`: it goes nowhere, and nobody can hurt it.
	 */
	void Begin(const FCataclysmFloorWay& InWay, ACataclysmSupplyWagonCharacter* InBody, float AlongCm,
			   float InBossRoomBeginsCm, bool bInAside);

	/** `Seconds` of it. `Escort` is whoever it goes with, or null. */
	void Step(float Seconds, const AActor* Escort);

	virtual void Tick(float DeltaSeconds) override;

	/** Whether the floor's boss stands, which it waits for. Told by the game mode. */
	void SetTheBossStands(bool bStands) { bBossStands = bStands; }

	/** It has been brought to the end of the dungeon: it stays where it is and nobody can hurt it. */
	void Deliver();

	/** Takes it out of the world. */
	void TakeAway();

	ECataclysmWagonState StateNow() const { return State; }
	ACataclysmSupplyWagonCharacter* BodyNow() const { return Body.Get(); }

	/** How much of its health it has left, 0 to 1. */
	float HealthShare() const;

	float WalkedCm() const { return Along; }
	float WayLengthCm() const { return Way.LengthCm(); }

	/** Whether it is near enough to the end of its way for the stairs to open. */
	bool IsAtTheWayOut() const { return Way.LengthCm() - Along <= AtTheWayOutWithinCm; }

	/** Whether it is in the room of a boss that is dead. */
	bool IsInTheBossesRoom() const { return !bBossStands && BossRoomBeginsCm >= 0.0f && Along > BossRoomBeginsCm; }

	/** The cells it has yet to roll over. For obstacles a rule puts on the floor. */
	TSet<FIntPoint> CellsStillToRoll() const;

	/** Where it is and every point it still turns at on its way; none when it goes nowhere. The floor map's line. */
	TArray<FVector> WayYetToRoll() const { return HasAWayToGo() ? Way.PointsFrom(Along) : TArray<FVector>(); }

	/** How near `Where` comes to the way it has yet to roll; the largest float when it goes nowhere. For solid things. */
	float NearestToItsWayCm(const FVector& Where) const;

	/** Where it is, on the ground: what the floor map marks. */
	FVector GroundPlace() const { return Ground; }

	/** What draws it. */
	const UCataclysmSupplyWagonLook* Drawn() const { return Look; }

private:
	/** Whether it rolls, or will again: not in an arena, nor once it is delivered or destroyed. */
	bool HasAWayToGo() const;

	/** How far it may roll now: to the end of its way, or to where it waits for the boss. */
	float StopsAtCm() const;

	/** Whether a hostile body or something solid stands where its front would be `AtCm` along the way. */
	bool IsHeldUpAt(float AtCm) const;

	/** Whether anything of either kind stands anywhere the wagon would be `AtCm` along the way. */
	bool IsFreeAt(float AtCm) const;
	bool IsClearOf(const FVector& Middle, float RadiusCm) const;

	void PutAt(float AtCm, float Seconds);
	void SetState(ECataclysmWagonState NewState);

	UPROPERTY()
	TObjectPtr<UCataclysmSupplyWagonLook> Look;

	TWeakObjectPtr<ACataclysmSupplyWagonCharacter> Body;
	FCataclysmFloorWay Way;
	float Along = 0.0f;
	float BossRoomBeginsCm = -1.0f;
	FVector Ground = FVector::ZeroVector;
	float Yaw = 0.0f;
	float HeldUpSeconds = 0.0f;
	bool bBossStands = false;
	bool bAside = false;
	ECataclysmWagonState State = ECataclysmWagonState::WaitsForThePlayer;
};
