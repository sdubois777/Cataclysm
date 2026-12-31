// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmWarSpearLooks.generated.h"

class ACataclysmGroundLook;
class ACataclysmMinion;
class ACataclysmModelLook;
class ACharacter;
class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/**
 * WHAT WAR'S SPEAR SHOWS AS MODELS beside its machines: iron through the foot of whoever is pinned, torn cloth on the arm and on the spear, the plank shields that
 * clap up round each machine Phalanx Stance helps, and the iron tips that come up round an Impaler that grows while it waits, each in a collar of lifted
 * floor. WHERE ITS THRUST ENDS: on the enemy it struck, or in a jet of dust when it struck nobody. AND THE FLOOR IT BREAKS
 * (`CataclysmWarGround.cpp`): slabs that stay tilted round each machine it brings up, cracks that run to them, the earth its plate waits in, the furrows
 * of feet that are dragged and the stone under a body slammed down. The machines are bodies
 * (`CataclysmMinionBodiesWar.cpp`), the effects are in `CataclysmSkillVisualsWarSpear.cpp`, and `docs/Skill_Looks.md`, "War", says what each means.
 */
struct CATACLYSM_API FCataclysmWarSpearLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** A skill trap waits from now on: iron tips come up round it, for an Impaler that grows while it does. Nothing for any other. */
	static void TrapIsArmed(const ACataclysmMinion& Trap);

	/**
	 * A machine is dragged to its player over the floor from here to there: a hemp rope from the player's hands to it, taut for so long before it
	 * moves and until it is there; the furrow its feet tear as it slides, and dust behind it.
	 */
	static void IsHauled(const ACataclysmMinion& Machine, FName SkillRow, const FVector& From, const FVector& To, float TautSeconds, float SlidesSeconds);

	/** A trap is seen to go off so much later than now: the iron tips that wait round an Impaler come up whole then, and not before. */
	static void TrapGoesOff(const ACataclysmMinion& Trap, float LaterSeconds);

	/**
	 * An enemy hangs on the spear of a Cavalry Charge and its feet drag from here to there, beginning after so long and taking so long: the two furrows
	 * of its heels are torn into the floor no faster than it is dragged, as one way. Nothing for a skill without that ground.
	 */
	static void IsDragged(AActor& User, FName SkillRow, const FVector& From, const FVector& To, float AfterSeconds, float ForSeconds);

	/** How wide the floor is broken along a crack of Iron Fortress and along the furrows of two heels: where its slabs lean and its dust settles. */
	static constexpr float CrackHalfWidthCm = 38.0f;
	static constexpr float FurrowHalfWidthCm = 23.0f;
	static constexpr float CrackStaysSeconds = 3.0f;
	static constexpr float FurrowsStaySeconds = 3.0f;
	/** The stone under a body that a Cavalry Charge slams down breaks two metres wide. */
	static constexpr float SlammedRadiusCm = 100.0f;
	static constexpr float SlammedStaysSeconds = 2.5f;
	/** The earth round the enemy an Impaler goes off under, for as long as it is pinned. */
	static constexpr float StakesBreakRadiusCm = 75.0f;
	static constexpr float StakesBreakSeconds = 2.0f;
};

/** WHAT OF THE SPEAR'S MODELS MOVES BY ITSELF, or holds several looks together, until it is told to end. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSpearPiece : public AActor
{
	GENERATED_BODY()

public:
	enum class EDoes : uint8
	{
		/** Nothing: it only ends the signs it was given. */
		Holds,
		/** Two torn strips under the spear's point. */
		ClothOnTheSpear,
		/** Three plank shields round a machine, on the floor. THEY TURN NEITHER WITH THE PLAYER NOR WITH THE MACHINE'S BOW. */
		Shields,
		/** Iron tips at uneven places, more of them as the circle they strike in grows; the whole stakes once it goes off. */
		Tips,
		/** From a machine that is dragged to the hands that drag it. */
		Rope,
		/** The floor a machine or a trap broke as it came: it stays broken until that one goes, or is dragged away. */
		BrokenFloor,
		/** What nailed an enemy down, through its foot and in the floor, for as long as it is pinned: a split stake of the Impaler, a bolt of the Ballista. */
		ThroughTheFoot,
	};

	static constexpr int32 ShieldsEach = 3;
	static constexpr float ClapsUpSeconds = 0.16f;
	static constexpr float OneAfterAnotherSeconds = 0.07f;
	static constexpr float FoldsDownSeconds = 0.3f;
	/** A MACHINE THAT SHOOTS AS ITS SHIELDS COME (every machine fires, an enchantment) has them flat for so long after its shot. */
	static constexpr float LiesFlatForAShotSeconds = 0.4f;
	static constexpr float ComesWithAShotWithinSeconds = 0.6f;
	/** How far a shield that lies is turned from one that stands upright. */
	static constexpr float LiesAtDegrees = 88.0f;
	/**
	 * A STANDING SHIELD LEANS BACK ON ITS PROP by so much, so that the light lies on its planks and the camera, which looks down, sees its face and not
	 * its upper edge. At ten degrees it stood in its own shade and was nearly black (the films of 2026-12-30).
	 */
	static constexpr float LeansBackDegrees = 22.0f;

	static constexpr int32 MostTips = 24;
	static constexpr float TipsFromCm = 220.0f;
	/** `ACataclysmMinion::TrapBlastGrowsToCm`, less than half a stake. */
	static constexpr float TipsToCm = 480.0f;
	/** The whole iron point of a stake (`tools/models/war_spear_round_2.py`), which is what "iron tips" are. */
	static constexpr float TipShowsCm = 26.0f;
	static constexpr float TipComesSeconds = 0.18f;
	/** AS THE FIVE ROUND THE ENEMY DO (`CataclysmMinionBodiesWar.cpp`). */
	static constexpr float StakesRiseSeconds = 0.1f;
	static constexpr float StakesSinkAfterSeconds = 0.8f;
	static constexpr float StakesSinkSeconds = 0.25f;
	/** THE COLLAR OF LIFTED FLOOR ROUND A TIP: how long one of its pieces is, how far from the tip it begins, and how far under the floor it waits. */
	static constexpr float CollarPieceFromCm = 17.0f;
	static constexpr float CollarPieceToCm = 25.0f;
	static constexpr float CollarOutCm = 8.0f;
	static constexpr float CollarComesFromBelowCm = 16.0f;

	ACataclysmSpearPiece();

	/** `On` is the player for the cloth, and the machine or the trap for the others. */
	static ACataclysmSpearPiece* Show(const AActor& On, FName SkillRow, EDoes What);

	/** Destroys, without its end, each whose machine or trap is gone with the floor. What is on the player or a machine that comes along stays. Returns how many. */
	static int32 EndWithTheFloor(UWorld& World);

	void Keep(TConstArrayView<ACataclysmModelLook*> Signs);
	/** It folds down, or goes at once, and is destroyed. MAY BE ASKED TWICE. */
	void Close();
	bool IsClosing() const { return bCloses; }
	/** The trap is seen to go off so much later: every stake that waited comes up whole then, and sinks back. */
	void GoOff(float LaterSeconds = 0.0f);
	/** The broken floor it holds open. */
	void KeepOpen(ACataclysmGroundLook* Ground);
	/** It stands through the foot that is nearer to where it came from: that way, flat on the floor, or nought for one that came from below. */
	void NailTheFoot(const FVector& CameFrom);
	/** How much of a bolt is in the stone, how steeply it stands in the foot, and how large the stake through a foot is against those round the enemy. */
	static constexpr float BoltInTheStoneCm = 22.0f;
	static constexpr float BoltStandsDegrees = 38.0f;
	static constexpr float StakeInAFootTimes = 0.55f;
	static constexpr float StakeInAFootSlantsDegrees = 18.0f;
	/** A foot stands so far before the middle of its body and so far beside it. */
	static constexpr float FootAheadCm = 13.0f;
	static constexpr float FootBesideCm = 10.0f;
	/** AN ENEMY THAT IS MOVED OFF ITS NAIL: once it stands so far from where it was nailed, the nail goes back into the floor within so long. */
	static constexpr float ComesOutWhenTheFootIsCm = 40.0f;
	static constexpr float ComesOutSeconds = 0.2f;
	int32 BrokenFloors() const { return Broken.Num(); }

	EDoes Does() const { return Doing; }
	const AActor* WhatItIsOn() const { return On.Get(); }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetModels() const { return Models; }
	/** From nought, flat on the floor, to one, upright. Read by tests. */
	float HowFarUp(int32 Shield) const { return Up[Shield]; }
	/** How many tips are out of the floor. Read by tests. */
	int32 TipsSeen() const;
	/** How many lifted pieces of floor lie round its tips, seen or still under the floor. Read by tests. */
	int32 CollarPieces() const { return Pieces.Num(); }

	virtual void Tick(float DeltaSeconds) override;

private:
	UStaticMeshComponent* Add(const TCHAR* Model, USceneComponent* To = nullptr);
	void MakeShields();
	void MakeTips();
	void PlaceTheCloth();
	/** False once they lie and are to go. */
	bool PlaceTheShields(float DeltaSeconds);
	bool PlaceTheTips(float DeltaSeconds);
	/** Every stake that waited comes out whole: a puff and a few stones at the foot of each. */
	void BreakOut();

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Models;

	/** The lifted pieces of floor round the tips: one for each of their two models. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Collars;

	TArray<TWeakObjectPtr<ACataclysmModelLook>> Its;
	TArray<TWeakObjectPtr<ACataclysmGroundLook>> Broken;
	/** Where what broke the floor stood then. */
	FVector BrokeAt = FVector::ZeroVector;
	bool HoldTheFloorOpen();
	TWeakObjectPtr<const AActor> On;
	FName SkillRow;
	EDoes Doing = EDoes::Holds;
	float Since = 0.0f;
	bool bCloses = false;
	float ClosesSince = 0.0f;

	float Up[ShieldsEach] = {};
	/** How long each has stood upright, below nought while it does not. */
	float Stood[ShieldsEach] = {-1.0f, -1.0f, -1.0f};
	float FlatUntil = 0.0f;
	float Yaw = 0.0f;
	float OutCm = 0.0f;
	/** The weapon the cloth was tied to: another one in the hand has none. */
	TWeakObjectPtr<const class UStaticMesh> TiedTo;

	struct FTip
	{
		FTransform Stands;
		float OutCm = 0.0f;
		float Up = 0.0f;
		/** Its collar: which of `Pieces`. */
		int32 FirstPiece = 0;
		int32 Pieces = 0;
	};
	TArray<FTip> Tips;
	/** One lifted piece of floor: which model, which of its drawings, and where it lies once it is up. */
	struct FPiece
	{
		int32 Kind = 0;
		int32 Instance = 0;
		FTransform Stands;
	};
	TArray<FPiece> Pieces;
	/** How the whole field of tips is turned, by its trap's own lot. */
	float TipsTurned = 0.0f;
	/** Whether what flies as the stakes come out whole has been thrown, for this time it went off. */
	bool bBrokeOut = false;
	float WentOffAt = -1.0f;
	/** How long its trap has been gone: one that a falling body set off is seen to go off a little later than it is destroyed. */
	float TrapGoneSeconds = 0.0f;

	/** Where the enemy stood when it was nailed, and how long, from where and how far the nail has been going back into the floor: below nought while it holds. */
	FVector NailedWhileItStoodAt = FVector::ZeroVector;
	float ComesOutSince = -1.0f;
	FVector ComesOutFrom = FVector::ZeroVector;
	float ComesOutByCm = 0.0f;
	/** False once the nail is gone. */
	bool StaysInTheFoot(float DeltaSeconds);

	FCataclysmLineBetween Line;
	float HaulsForSeconds = 0.0f;
	bool PlaceTheRope();
	friend struct FCataclysmWarSpearLooks;
};
