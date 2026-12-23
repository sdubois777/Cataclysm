// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "GameFramework/Actor.h"
#include "CataclysmFunerealProcession.generated.h"

class ACataclysmDungeonFloor;
class UStaticMesh;
class UStaticMeshComponent;
struct FCataclysmFloorPlan;

/**
 * Funereal Procession's coffin as something that can be struck. It has no look of its own: `ACataclysmFunerealProcession`
 * draws the coffin, whole, carried, set down and broken.
 *
 * NOBODY'S TARGET AND NOT TO BE HURT WHILE A BEARER STANDS. The owner, issue #3025: "Make the coffin immune to damage
 * until the 6 boss poll bearers are defeated." Nobody's target as well, because the owner had what cannot be hurt taken
 * out of the targets twice (issues #2996 and #3029): minions stood striking it for nothing.
 */
UCLASS()
class CATACLYSM_API ACataclysmProcessionCoffinCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()

public:
	ACataclysmProcessionCoffinCharacter();

	/** How wide and how tall what can be struck is, in centimetres: about the coffin lying down, at the Boss size. */
	static constexpr float RadiusCm = 110.0f;

	virtual bool IsNeverATarget() const override { return bCannotBeHurt || Super::IsNeverATarget(); }
	virtual bool PassesThroughEveryBody() const override { return bCannotBeHurt || Super::PassesThroughEveryBody(); }

	/** Lets it be struck and hurt, which it is not until then: every bearer has fallen. */
	void LayBare();
};

/** What Funereal Procession's bearers and coffin are doing. */
UENUM(BlueprintType)
enum class ECataclysmProcessionPhase : uint8
{
	/** The bearers walk to the way out with the coffin between them, and harm nobody. */
	Carrying,

	/** One of them was struck: the coffin is set down and they fight. */
	Fighting,

	/** Nobody left to fight: they walk back to their places at the coffin, to lift it. */
	Returning,

	/** Every bearer has fallen: the coffin lies there and can be broken. */
	CoffinAlone,

	/** The coffin was broken. */
	Broken,

	/** They reached the way out and are gone from this floor. */
	Left
};

/**
 * Funereal Procession on one floor: six creatures of the Boss rung that carry a coffin to the way out. Issue #3025.
 *
 * THE OWNER, 2026-12-02: "I think instead we should make it so 6 Boss creatures escort a coffin through the dungeon. The
 * coffin should drop items and should have significantly increased loot rarity along with the pole bearers. Make it spawn
 * at some random point on the floor and move towards the exit. If it gets to the exit, it does it again on the next
 * floor. If not, it's defeated and stops spawning so the player can only claim the loot once. Make the coffin immune to
 * damage until the 6 boss poll bearers are defeated." The figures are the coordinating session's of 2026-12-23; each
 * stands beside its constant.
 *
 * WHO DOES WHAT. `ACataclysmDungeonGameMode` chooses the cell, spawns the seven, remembers from floor to floor who has
 * fallen and pays the loot. This actor moves them, starts and ends the fight and draws the coffin. The brain of a bearer
 * in its place (`ACataclysmEnemyCharacter::bBearsTheCoffin`) only walks to `CoffinPlace`; a bearer that fights is an
 * ordinary creature.
 *
 * IT TICKS, and its tick only calls `Step`, which a test calls itself: an automation test's world never ticks.
 */
UCLASS()
class CATACLYSM_API ACataclysmFunerealProcession : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmFunerealProcession();

	/** Six bearers, three on each pole. The owner's number. */
	static constexpr int32 Bearers = 6;

	/** The rung each stands at: `ACataclysmEnemyCharacter::FirstBossRarityStep`, the first that is a Boss. */
	static constexpr int32 BearersRung = 4;

	/** 0.8 m a second, so that a walk lasts about 160 s in the middle of the measured floors. */
	static constexpr float WalkCmPerSecond = 80.0f;

	/** It begins at least this share of the floor's longest walk from the way out. */
	static constexpr float LeastShareOfTheLongestWalk = 0.5f;

	/** How many of them fight at first; the others stay at the coffin. All six at once kill a new character in seconds. */
	static constexpr int32 FightFirst = 3;

	/** They lift the coffin again after this long with nobody to fight. */
	static constexpr float LiftsAfterSeconds = 10.0f;

	/**
	 * A blow on one that stayed at the coffin brings all the others in as well, whether it lives or dies of it, but not in
	 * this first second: one area blow strikes several of them at once, and it would always bring all six. A judgement.
	 */
	static constexpr float FirstBlowsSeconds = 1.0f;

	/** Where the coffin is drawn from, and broken. In no pack: made for Death by this project. */
	static const TCHAR* const WholeCoffinPath;
	static const TCHAR* const BrokenCoffinPath;

	/**
	 * Where a procession begins on `Plan`: a random cell with open ground on all eight sides, at least
	 * `LeastShareOfTheLongestWalk` of the longest walk from the way out, that cannot be seen from the entrance, which is
	 * how "never in the room the player arrives in" is asked of a floor that keeps no list of its rooms. Where a small
	 * cavern has no such cell, the one furthest from the entrance of those far enough from the way out. (-1, -1) on a
	 * floor with none. Never on or beside a cell of `MayBeShut`, which `Plan` shows open and a barrier or gate can shut.
	 */
	static FIntPoint StartCellFor(const FCataclysmFloorPlan& Plan, FRandomStream& Stream,
								  const TSet<FIntPoint>& MayBeShut = TSet<FIntPoint>());

	/**
	 * The way from `From` to the plan's exit, in cell coordinates, where a cell's middle is a whole number. Along the
	 * corners between cells wherever the four cells round a corner are open, so that six wide bodies walk down the middle
	 * of a corridor two cells across and not along its wall; straight across open ground. Cell by cell where no such way
	 * leads to the exit. Empty when nothing does.
	 */
	static TArray<FVector2D> WayToTheExit(const FCataclysmFloorPlan& Plan, FIntPoint From);

	/**
	 * Places the bearers and the coffin on `InWay`, `AlongCm` of the way walked. A null bearer has fallen. With none left
	 * the coffin lies alone. `InMayBeShut` is the cells of `InFloor` that a barrier or a gate shuts and opens: they stand
	 * still before one that is shut, and walk on when it opens.
	 */
	void Begin(const TArray<FVector>& InWay, const TArray<ACataclysmEnemyCharacter*>& InBearers,
			   ACataclysmProcessionCoffinCharacter* InCoffin, float AlongCm, const TSet<FIntPoint>& InMayBeShut,
			   const ACataclysmDungeonFloor* InFloor);

	/** `Seconds` of all of it. */
	void Step(float Seconds);

	virtual void Tick(float DeltaSeconds) override;

	/** Takes the bearers still standing, the coffin and this actor out of the world. Nobody is paid. */
	void TakeAway();

	ECataclysmProcessionPhase PhaseNow() const { return Phase; }

	/** The bearer in place `Index` of the six, or null once it has fallen. */
	ACataclysmEnemyCharacter* BearerAt(int32 Index) const;

	/** How many stand, or how many reached the way out once they have. */
	int32 BearersStanding() const;

	/** Which of the six `Who` is, standing or just fallen, or `INDEX_NONE`. */
	int32 PlaceOfBearer(const AActor* Who) const;

	ACataclysmProcessionCoffinCharacter* CoffinNow() const { return Coffin.Get(); }

	/** How much of its health bearer `Index` has left, 0 to 1: 0 once fallen. For the save. */
	float BearersHealthShare(int32 Index) const;
	float CoffinsHealthShare() const;

	/** How far along the way the coffin is, and how long the way is. */
	float WalkedCm() const { return Along; }
	float WayLengthCm() const { return Length; }

	/** Whether a barrier or a gate on their way is shut before them, or on them. */
	bool IsTheWayShut() const;

	/** The cells they have yet to walk over, wide enough for all six: none once they are past walking. For obstacles. */
	TSet<FIntPoint> CellsStillToWalk() const;

	/** Where the coffin is, on the ground: what the floor map marks. */
	FVector GroundPlace() const { return Ground; }

	/** The bearer's place `Slot` when `Standing` of them carry, from the coffin's middle: forward and to the right. */
	static FVector2D PlaceBesideTheCoffin(int32 Slot, int32 Standing);

	/** What draws the coffin. For tests. */
	const UStaticMeshComponent* CoffinDrawn() const { return CoffinLook; }

private:
	FVector WayAt(float AtCm) const;
	/** Every cell the six are on or beside with the coffin `AtCm` along the way. */
	void AddCellsAt(float AtCm, TSet<FIntPoint>& Out) const;
	FVector SlotAt(const FVector& Middle, int32 Slot, int32 Standing) const;
	void SetPhase(ECataclysmProcessionPhase NewPhase);
	void SeeWhoFell();
	void BeginTheFight();
	void SendToFight(ACataclysmEnemyCharacter& Bearer);
	void SendTheOthersToFight();
	void CallToItsPlace(ACataclysmEnemyCharacter& Bearer);
	void PutInItsPlace(ACataclysmEnemyCharacter& Bearer, int32 Slot, int32 Standing) const;
	void StepCarrying(float Seconds);
	void StepFighting(float Seconds);
	void StepReturning(float Seconds);
	void DrawTheCoffin(float Seconds);
	TArray<ACataclysmEnemyCharacter*> Standing() const;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> CoffinLook;

	/** The engine's cube, drawn in a floor or a test where the coffin's own model is missing. */
	UPROPERTY()
	TObjectPtr<UStaticMesh> StandInMesh;

	TWeakObjectPtr<ACataclysmEnemyCharacter> TheSix[Bearers];
	bool bStood[Bearers] = {};
	TWeakObjectPtr<ACataclysmProcessionCoffinCharacter> Coffin;

	TWeakObjectPtr<const ACataclysmDungeonFloor> Floor;
	TSet<FIntPoint> MayBeShut;
	TArray<FVector> Way;
	TArray<float> WayAlong;
	float Length = 0.0f;
	float Along = 0.0f;
	FVector Ground = FVector::ZeroVector;
	float Yaw = 0.0f;

	ECataclysmProcessionPhase Phase = ECataclysmProcessionPhase::Carrying;
	float SecondsInPhase = 0.0f;
	float QuietSeconds = 0.0f;
	float HeldSeconds = 0.0f;
	/** How high the coffin's lowest point is while they carry it: its poles in their hands, or on the head of the last one. */
	float CarriedAtCm() const;

	/** How high the coffin's lowest point is drawn now, between the ground and `CarriedAtCm`. */
	float LiftCm = 0.0f;
	float BodyHeightCm = 0.0f;
	/** How many times a Common's size the bearers and the coffin are. */
	float BodyScale = 1.0f;
	/** How many stood when the last part of it began: how many left, once they have. */
	int32 LeftStanding = 0;
};
