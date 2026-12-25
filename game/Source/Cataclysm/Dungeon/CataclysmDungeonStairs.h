// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmDungeonStairs.generated.h"

class UInstancedStaticMeshComponent;
class UStaticMeshComponent;

/** Broadcast when the player has reached the stairs and is going down. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FCataclysmStairsTaken);

/**
 * The way down to the next floor: a marker at the floor's exit that notices when
 * the player reaches it.
 *
 * WHAT IT IS FOR. `FCataclysmFloorGenerator` has chosen an exit cell on every
 * floor since the generator was written, `ACataclysmDungeonFloor::ExitWorld`
 * has been able to say where it is in the world, and nothing stood there or did
 * anything when the player walked to it. The floor number was a setting.
 *
 * IT NOTICES BY DISTANCE RATHER THAN BY OVERLAP, which is the pattern this
 * project already uses for picking a drop up off the ground:
 * `UCataclysmDropPickup::IsWithinPickupRange` compares two positions and there is
 * no trigger volume anywhere in the module. The reason to copy it is not
 * consistency. An overlap needs a collision component with overlap events turned
 * on, the right collision channels, and a pawn that generates overlaps against
 * it, and every one of those fails silently -- which is exactly how
 * `bCanEverAffectNavigation` left the dungeon floor with no navigation mesh and
 * nothing but a navigation test noticed. A distance is one number and a test can
 * ask for it without a physics scene.
 *
 * WHAT IS SEEN AND WHAT IS WALKED ON ARE TWO THINGS. Real stairs go *down*, and
 * down needs a hole in the floor: the floor is one ground block per walkable cell
 * with nothing under it, so cutting a hole would show the void. So the model
 * (`LookMeshPath`, `tools/models/dungeon_stairs.py`) has its flight inside a
 * platform 60 cm high, where each tread is shorter, narrower and darker than the
 * one before. That looks deep from the game's camera, which never turns, so the
 * model faces that camera on every floor. The three blocks the owner approved as
 * a stand-in on 2026-08-21 stay where they were, unseen, and are what is walked
 * on; without the model they are seen as before. The floor change is a teleport,
 * so the shape is what a player looks for and not what they travel through.
 */
UCLASS()
class CATACLYSM_API ACataclysmDungeonStairs : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDungeonStairs();

	// ----------------------------------------------------------------------
	// Size
	// ----------------------------------------------------------------------

	/**
	 * How close the player must come, in centimetres, measured flat.
	 *
	 * TWO METRES IS HALF A CELL, so the player has to be standing on the stairs'
	 * own cell rather than walking past the next one along. It is measured
	 * ignoring height because the marker is a platform the player may be standing
	 * on top of, and a distance that included height would need the player to be
	 * at the marker's own height as well as its position.
	 */
	static constexpr float ReachCm = 200.0f;

	/**
	 * How often it looks to see whether the player has arrived, in seconds.
	 *
	 * A QUARTER SECOND, THE SAME AS AN ENEMY'S BRAIN, and the arithmetic that
	 * makes it safe is worth writing down. The fastest designed player class
	 * moves at 4.6 metres a second, so it covers 1.15 metres between two looks,
	 * and the reach above is four metres across. A player running straight
	 * through the middle is inside it for at least three looks. Sampling a
	 * position is how a fast-moving thing gets missed, and this is why it is not
	 * missed.
	 */
	static constexpr float LookIntervalSeconds = 0.25f;

	/** How many steps the marker is built from. */
	static constexpr int32 TierCount = 3;

	/**
	 * How much taller each step is than the one outside it, in centimetres.
	 *
	 * TWENTY IS WELL UNDER WHAT A CHARACTER CAN STEP OVER, which Unreal's
	 * `UCharacterMovementComponent::MaxStepHeight` puts at 45 by default. So the
	 * player walks up the marker rather than being stopped by it, and a creature
	 * that wanders onto it can walk off again.
	 */
	static constexpr float TierRiseCm = 20.0f;

	/** How wide the outermost step is, in centimetres. One cell. */
	static constexpr float WidestTierCm = 400.0f;

	/** How much narrower each step is than the one outside it, in centimetres. */
	static constexpr float TierNarrowingCm = 100.0f;

	/** The engine's unit cube, which the steps are drawn with. 100 cm a side. */
	static const TCHAR* StepMeshPath;

	/** The stairs as they are seen, and the grate that lies over them while they are shut. */
	static const TCHAR* LookMeshPath;
	static const TCHAR* GrateMeshPath;

	/** The low dust that comes up where the grate has fallen. */
	static const TCHAR* GrateDustPath;

	/** Turns the two models so that the flight goes down away from the camera, which looks along the world's +X. */
	static constexpr float LookYaw = 90.0f;

	// ----------------------------------------------------------------------
	// Where it is
	// ----------------------------------------------------------------------

	/**
	 * Puts the marker somewhere, building its steps if they are not built yet.
	 *
	 * MOVED RATHER THAN REPLACED when the floor changes. One actor is spawned per
	 * dungeon and walks down it with the player, which is one fewer thing to
	 * destroy at the wrong moment.
	 *
	 * @param Where the top of the walking surface at the floor's exit
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	void PlaceAt(const FVector& Where);

	/**
	 * SOMETHING LIES ON THEM, `TopCm` high: the wings of the Blood Gates, the Infernal Seal. The blocks are hidden, and no one
	 * of them is higher than it, so that whoever walks there walks on what lies there. The coordinating session, 2026-12-24.
	 */
	void LieUnder(float TopCm);

	/** What lay on them opens: they come up again so many seconds later, or at once. */
	void Rise(float AfterSeconds, bool bAtOnce);

	static constexpr float RisesInSeconds = 0.7f;

	/** Whether they lie under something, or are still coming up. */
	bool AreDown() const { return LidCm > 0.0f; }

	/** How high this block stands now, 0 the lowest and widest. */
	float HeightOfStep(int32 Tier) const;

	/** One step of their coming up; the tick's. */
	void AdvanceSteps(float Seconds);

	/** Nobody goes down while what lies on them is open to the rule and has not opened to the eye. */
	bool bWaitsForItsLid = false;

	// ----------------------------------------------------------------------
	// The grate over them while they are shut
	// ----------------------------------------------------------------------

	/**
	 * A RULE HOLDS THEM SHUT, and nothing of that rule lies on them: a rusted grate lies over the opening. The coordinating
	 * session, 2026-12-24. Until then nothing on the stairs of a floor with a boss showed that they were shut.
	 */
	void Bar();

	/** Nothing holds them shut any more: the grate falls into the dark, or is gone at once, as after a load. */
	void Unbar(bool bAtOnce);

	static constexpr float GrateFallsInSeconds = 0.4f;
	/** So far it falls, which is under the floor, and so far it tips on the way, its far end first. */
	static constexpr float GrateFallsCm = 80.0f;
	static constexpr float GrateTipsDegrees = 12.0f;

	/** Whether the grate lies there or is still falling: nobody goes down before it is gone. */
	bool AreBarred() const { return GrateFallen < 1.0f; }

	/** How much of its way down the grate has fallen, 0 while it lies there and 1 when it is gone. */
	float HowFarTheGrateFell() const { return GrateFallen; }

	/** Whether the stairs themselves are seen, their model or, without it, their blocks. */
	bool AreSeen() const;

	/** Whether the grate is seen. Not while something lies on the stairs. */
	bool GrateIsSeen() const;

	virtual void Tick(float DeltaSeconds) override;

	/** Whether a position is close enough to take the stairs. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	bool IsWithinReach(const FVector& Where) const;

	// ----------------------------------------------------------------------
	// Taking them
	// ----------------------------------------------------------------------

	/**
	 * Takes the stairs if the position given is close enough.
	 *
	 * SPLIT FROM `LookForThePlayer` SO A TEST CAN REACH IT. An automation test
	 * has no player controller and cannot be given one -- `CataclysmTestWorld.h`
	 * records why -- so a check that only ever ran against
	 * `GetFirstPlayerController` would be a check nothing covers, and the whole
	 * floor change behind it would be untested with it.
	 *
	 * @return whether the stairs were taken
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool ArriveAt(const FVector& Where);

	/**
	 * Looks at where the player is standing and takes the stairs if they have
	 * arrived. Called on a timer while watching.
	 *
	 * @return whether the stairs were taken
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	bool LookForThePlayer();

	/**
	 * Ignore the player until a look finds them out of reach. `Chaos_Unstable_Portal`;
	 * issues #1820 and #41. A portal that did not take the player down would otherwise
	 * roll again on every look while they stand on it -- four times a second -- so each
	 * step onto it is one roll only once they have stepped off first. `ArriveAt` does not
	 * read this; the looks do.
	 */
	void RequireThePlayerToLeaveFirst() { bPlayerMustLeaveFirst = true; }

	/** Whether the stairs are waiting for the player to step off. */
	bool WaitsForThePlayerToLeave() const { return bPlayerMustLeaveFirst; }

	/** Broadcast when the player reaches the stairs. */
	UPROPERTY(BlueprintAssignable, Category = "Cataclysm|Dungeon")
	FCataclysmStairsTaken OnTaken;

	// ----------------------------------------------------------------------
	// Watching
	// ----------------------------------------------------------------------

	/** Starts looking for the player every `LookIntervalSeconds`. */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	void StartWatching();

	/**
	 * Stops looking.
	 *
	 * WHAT IT IS FOR IS NOT TIDINESS. The floor is rebuilt from inside the
	 * broadcast this actor makes, and the player is moved to the new entrance
	 * during it. Stopping first means a second look cannot arrive part way
	 * through and take the stairs again on a floor that is being replaced.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Dungeon")
	void StopWatching();

	/** Whether it is looking for the player. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	bool IsWatching() const;

	/** The stairs as they are seen. Nothing collides with it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UStaticMeshComponent> Look;

	/** The grate over their opening. Nothing collides with it: who stands on it stands on the highest block. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UStaticMeshComponent> Grate;

	/** The steps as they are walked on: instances of one block, seen only where the model is missing. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Steps;

	/** How many step blocks were built. `TierCount` once placed. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Dungeon")
	int32 StepBlockCount() const;

private:
	/** Builds the steps, discarding any built before. */
	void BuildSteps();
	FTransform StepAt(int32 Tier) const;
	void PlaceTheSteps();
	void RaiseTheGratesDust() const;

	/** How high what lies on them is, or nothing; how much of their own height they have; and how long until they rise. */
	float LidCm = 0.0f;
	float Up = 1.0f;
	float RisesAfterSeconds = 0.0f;
	bool bRises = false;

	/** See `HowFarTheGrateFell`. */
	float GrateFallen = 1.0f;
	bool bGrateFalls = false;

	/**
	 * What the timer calls.
	 *
	 * A WRAPPER BECAUSE A TIMER WANTS A FUNCTION RETURNING NOTHING, and
	 * `LookForThePlayer` returns whether the stairs were taken, which is what
	 * makes it worth calling from a test.
	 */
	void LookForThePlayerOnTimer();

	/** The timer that looks for the player. */
	FTimerHandle LookHandle;

	/** See `RequireThePlayerToLeaveFirst`. */
	bool bPlayerMustLeaveFirst = false;
};
