// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmFloorSourceCharacter.h"
#include "Dungeon/CataclysmSiege.h"
#include "GameFramework/Actor.h"
#include "CataclysmSiegeWeaponCharacter.generated.h"

class UBoxComponent;
class UStaticMeshComponent;

/** What stands in a gun pit and stops a body there, whole or broken: the blocks of its row in `CataclysmFieldPieces`. A shot passes them. */
USTRUCT()
struct CATACLYSM_API FCataclysmSiegeBody
{
	GENERATED_BODY()

	/** Puts the row's model and blocks on `Owner`, `FloorZ` below its root. False without a row. Of a wreck, `WasThere` is the whole piece. */
	bool PutOn(AActor& Owner, const TCHAR* Piece, float FloorZ, const TCHAR* WasThere = nullptr);

	/** What of a broken piece stops a body: nothing that the whole one did not stop. */
	static TArray<struct FCataclysmFieldPieceStop> StopsOfAWreck(const struct FCataclysmFieldPieceRow& Whole, const struct FCataclysmFieldPieceRow& Broken);

	/** While it turns the navigation is not told of it at every step, but once as it stands still again. */
	void TellTheNavigation(bool bNow);

	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Model;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> Blocks;

	/** The same places as what is aimed at, clicked on and searched for: they stop nobody. A wreck has none. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UBoxComponent>> Targets;
	static const FName TargetTag;
	void BeATarget(AActor& Owner, double PieceHighCm);

	/** No higher than this: above it a trebuchet is an arm and air. */
	static constexpr double TargetsAtMostHighCm = 260.0;

	/** Another model on `Owner`, without any stop and lit like the first. Null when it has no file. */
	static UStaticMeshComponent* Hang(AActor& Owner, const TCHAR* Part, const FVector& Where);
};

/**
 * A bombard, catapult or trebuchet of War's siege, floors 4 to 7: one in each gun pit, and the stairs open when all four are
 * destroyed.
 *
 * A FLOOR SOURCE, as a Rift's altar is, and for its reasons. It has no brain: `ACataclysmDungeonGameMode::StepTheSiege` says
 * which weapon of the floor fires and when, so that only one shot is under way at a time. Nothing stuns, moves or slows it, for
 * there is nothing in it that could be.
 *
 * ITS CAPSULE IS THE TARGET AND STOPS NOBODY; what stops a body are the blocks of its model, so that one can stand at the wheel of
 * a long and narrow bombard. IT TURNS TO THE PLAYER, but for the trebuchet, whose pit has no room for that and whose
 * bale goes so high that one does not see it leave to the side.
 *
 * IT MOVES AS IT FIRES (`FCataclysmSiegePose`): the bombard is kicked back, the catapult's arm strikes up against its beam, the trebuchet's
 * swings over and its weight drops. What stops a body stays where it is meanwhile.
 *
 * ITS DEATH PAYS as a Legendary's does, and the broken model is left in its place (`ACataclysmSiegeWreck`), which stops a body nowhere the whole one did not.
 */
UCLASS()
class CATACLYSM_API ACataclysmSiegeWeaponCharacter : public ACataclysmFloorSourceCharacter
{
	GENERATED_BODY()

public:
	/** How fast it turns, and how far the player may walk round it before it follows him. */
	static constexpr float TurnsDegreesASecond = 75.0f;
	static constexpr float FollowsFromDegrees = 14.0f;

	/** Puts one in its pit, `Where` on the floor. Null without a world. */
	static ACataclysmSiegeWeaponCharacter* Raise(UWorld* World, ECataclysmSiegeWeapon Kind, const FVector& Where);

	ECataclysmSiegeWeapon Kind() const { return Weapon; }
	FVector FootOnTheFloor() const;

	/**
	 * How far its middle is from the edge that `From` stands before: eight metres of trebuchet are no cylinder, and whoever stands at its
	 * long end strikes what is in front of him. A player, a minion and a swing all measure by it (`UCataclysmTargeting::BodyRadiusToward`).
	 */
	float EdgeTowardCm(const FVector& From) const;

	/** Whether a line of that half width touches one of its blocks: a thrust, a dash, a shot or a chain. Its middle may be four metres off. */
	bool IsTouchedByALine(const FVector& Start, const FVector& End, float HalfWidthCm) const;

	/** Where whoever comes from `From` walks to, to strike it: open ground before its edge, at his height. Never further from its middle than it is long. */
	FVector GroundBefore(const FVector& From) const;
	static constexpr float BeforeItsEdgeCm = 30.0f;

	/** Where what it fires leaves it. */
	FVector Mouth() const;

	static bool Turns(ECataclysmSiegeWeapon Of) { return Of != ECataclysmSiegeWeapon::Trebuchet; }

	/** How it is turned when it is set down: toward the city, as the field's are, but the one that cannot turn toward where the player comes from. */
	static double StandsTurned(ECataclysmSiegeWeapon Of) { return Turns(Of) ? 0.0 : 180.0; }

	/** Whom it turns to, or nobody. `Tick` turns it, but not while a shot leaves it. */
	void Follow(const AActor* Whom) { Followed = Whom; }

	/** How far it still has to turn to look at `Where`, in degrees from -180 to 180. */
	float StillToTurn(const FVector& Where) const;

	const FCataclysmSiegeBody& Body() const { return Stands; }

	/** Its shot leaves in so many seconds: it begins to move in time for that. */
	void FireIn(float Seconds);

	/** Puts its parts where they are so long after its shot has left. The film asks for single moments. */
	void Show(float SinceTheShotLeft);

	/** Whether it is made of parts that move. Without their files it is the field's whole model. */
	bool IsOfParts() const { return Arm || Wall; }

	// THE WHOLE OF IT IS ITS MODEL'S SIZE at every rung, and the trebuchet's a little less than the field's.
	virtual float MostBodyScale() const override { return static_cast<float>(FCataclysmSiege::DrawnAt(Weapon)); }
	virtual void Tick(float DeltaSeconds) override;
	virtual void HandleDeath() override;

private:
	void Become(ECataclysmSiegeWeapon NewKind);
	void TakeApart();

	UPROPERTY(Transient)
	FCataclysmSiegeBody Stands;

	/** What moves by itself. Each is null where its weapon has none. */
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Arm;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Wall;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Hook;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Weight;
	UPROPERTY(Transient)
	TObjectPtr<UStaticMeshComponent> Cord;
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Load;

	/** The trebuchet's bale burns from the moment its circle lies. */
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> Alight;

	/** From the moment its shot leaves. Past the end of the movement it is at rest. */
	float SinceItLeft = 1000.0f;

	TWeakObjectPtr<const AActor> Followed;
	ECataclysmSiegeWeapon Weapon = ECataclysmSiegeWeapon::Bombard;
	bool bTurning = false;
};

/**
 * What is left of one: the broken model, where the whole one stood and turned as it was. It stays until the floor is left.
 *
 * AS IT BURSTS beams, wheels and hoops fly off it to both sides and lie there; they stop nobody. A game that is loaded finds them lying.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSiegeWreck : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSiegeWreck();

	static ACataclysmSiegeWreck* Leave(UWorld* World, ECataclysmSiegeWeapon Kind, const FVector& OnTheFloor, float YawDegrees, bool bBursts);

	virtual void Tick(float DeltaSeconds) override;

	/** Puts what flies where it is so long after the burst. */
	void Show(float SinceTheBurst);

	/** One thing that flies off: where it begins and comes to lie, in the wreck's own axes, and how. */
	struct FThrown
	{
		const TCHAR* Part = nullptr;
		FVector From = FVector::ZeroVector;
		FVector To = FVector::ZeroVector;
		double Yaw = 0.0;
		double Scale = 1.0;
		float Seconds = 0.7f;
		int32 Turns = 1;
	};
	static TArray<FThrown> WhatFlies(ECataclysmSiegeWeapon Kind, int32 Seed);

	/** The last one of this floor, for whoever keeps what is to go with it. */
	const FCataclysmSiegeBody& Body() const { return Lies; }
	ECataclysmSiegeWeapon Kind() const { return Weapon; }

private:
	UPROPERTY(Transient)
	FCataclysmSiegeBody Lies;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Pieces;
	TArray<FThrown> Flying;
	float SinceTheBurst = 0.0f;

	ECataclysmSiegeWeapon Weapon = ECataclysmSiegeWeapon::Bombard;
};
