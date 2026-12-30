// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmWarSpearLooks.generated.h"

class ACataclysmMinion;
class ACataclysmModelLook;
class ACharacter;
class UStaticMeshComponent;

/**
 * WHAT WAR'S SPEAR SHOWS AS MODELS beside its machines: iron through the foot of whoever is pinned, torn cloth on the arm and on the spear, the plank shields that
 * clap up round each machine Phalanx Stance helps, and the iron tips that come up round an Impaler that grows while it waits. The machines are bodies
 * (`CataclysmMinionBodiesWar.cpp`), the effects are in `CataclysmSkillVisualsWarSpear.cpp`, and `docs/Skill_Looks.md`, "War", says what each means.
 */
struct CATACLYSM_API FCataclysmWarSpearLooks
{
	/** The one that `CataclysmSkillOtherLooks.cpp` lists. */
	static const FCataclysmOtherLook& Look();

	/** A skill trap waits from now on: iron tips come up round it, for an Impaler that grows while it does. Nothing for any other. */
	static void TrapIsArmed(const ACataclysmMinion& Trap);

	/** A rope from the player's hands to a machine that is dragged to them, for as long as that takes. */
	static void IsHauled(const ACataclysmMinion& Machine, FName SkillRow, float Seconds);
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
	};

	static constexpr int32 ShieldsEach = 3;
	static constexpr float ClapsUpSeconds = 0.16f;
	static constexpr float OneAfterAnotherSeconds = 0.07f;
	static constexpr float FoldsDownSeconds = 0.3f;
	/** A MACHINE THAT SHOOTS AS ITS SHIELDS COME (every machine fires, an enchantment) has them flat for so long after its shot. */
	static constexpr float LiesFlatForAShotSeconds = 0.4f;
	static constexpr float ComesWithAShotWithinSeconds = 0.6f;
	/** How far a shield that lies is turned from one that stands. */
	static constexpr float LiesAtDegrees = 88.0f;

	static constexpr int32 MostTips = 24;
	static constexpr float TipsFromCm = 220.0f;
	/** `ACataclysmMinion::TrapBlastGrowsToCm`, less than half a stake. */
	static constexpr float TipsToCm = 480.0f;
	static constexpr float TipShowsCm = 22.0f;
	static constexpr float TipComesSeconds = 0.18f;
	/** AS THE FIVE ROUND THE ENEMY DO (`CataclysmMinionBodiesWar.cpp`). */
	static constexpr float StakesRiseSeconds = 0.1f;
	static constexpr float StakesSinkAfterSeconds = 0.8f;
	static constexpr float StakesSinkSeconds = 0.25f;

	ACataclysmSpearPiece();

	/** `On` is the player for the cloth, and the machine or the trap for the others. */
	static ACataclysmSpearPiece* Show(const AActor& On, FName SkillRow, EDoes What);

	/** Destroys, without its end, each whose machine or trap is gone with the floor. What is on the player or a machine that comes along stays. Returns how many. */
	static int32 EndWithTheFloor(UWorld& World);

	void Keep(TConstArrayView<ACataclysmModelLook*> Signs);
	/** It folds down, or goes at once, and is destroyed. MAY BE ASKED TWICE. */
	void Close();
	bool IsClosing() const { return bCloses; }
	/** The trap has gone off: every stake that waited comes up whole, and sinks back. */
	void GoOff();

	EDoes Does() const { return Doing; }
	const AActor* WhatItIsOn() const { return On.Get(); }
	const TArray<TObjectPtr<UStaticMeshComponent>>& GetModels() const { return Models; }
	/** From nought, flat on the floor, to one, upright. Read by tests. */
	float HowFarUp(int32 Shield) const { return Up[Shield]; }
	/** How many tips are out of the floor. Read by tests. */
	int32 TipsSeen() const;

	virtual void Tick(float DeltaSeconds) override;

private:
	UStaticMeshComponent* Add(const TCHAR* Model, USceneComponent* To = nullptr);
	void MakeShields();
	void MakeTips();
	void PlaceTheCloth();
	/** False once they lie and are to go. */
	bool PlaceTheShields(float DeltaSeconds);
	bool PlaceTheTips(float DeltaSeconds);

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Models;

	TArray<TWeakObjectPtr<ACataclysmModelLook>> Its;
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
	};
	TArray<FTip> Tips;
	float WentOffAt = -1.0f;
	/** How long its trap has been gone: one that a falling body set off is seen to go off a little later than it is destroyed. */
	float TrapGoneSeconds = 0.0f;

	FCataclysmLineBetween Line;
	float HaulsForSeconds = 0.0f;
	bool PlaceTheRope();
	friend struct FCataclysmWarSpearLooks;
};
