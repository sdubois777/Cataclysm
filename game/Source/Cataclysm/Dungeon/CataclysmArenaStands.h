// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmColosseumShape.h"
#include "GameFramework/Actor.h"
#include "CataclysmArenaStands.generated.h"

class ACataclysmDungeonFloor;
class UAnimSequence;
class UMaterialInterface;
class UProceduralMeshComponent;
class USkeletalMeshComponent;

/**
 * ONE SECTION OF THE STANDS ABOVE THE WAR CATACLYSM'S COLOSSEUM WALL, with the Warlord's army in it
 * (`docs/Proposal_War_Cataclysm_Boss.md`, "The room: the arena"), slice L2: "Above the wall, in four sections, one over
 * each quarter of the sand. His army stands in them ... A section that is about to fire stands up and raises its bows,
 * which is the warning the player reads."
 *
 * THE FLOOR RAISES FOUR, one over each quarter, only in the colosseum (`ACataclysmDungeonFloor::Build`), and destroys
 * them when it builds again, as it does the gates.
 *
 * NONE AT THE WEST END, THE CAMERA'S SIDE: the two western sections stop `WestEndCm` west of the centre, measured on the
 * wall's inner face (the coordinating session's ruling of 2026-12-09, applied as the proposal states it: "from (-12,
 * -15.6) round by the west great gate to (-12, +15.6)").
 *
 * SCENERY AND NOTHING ELSE. A bank of the walls' material outside the wall's outer face, as tall as the wall, and
 * `BodiesPerSection` War creature bodies on it facing the sand. Nothing in it is targeted, walks or takes damage: it is
 * an actor with no ability system, no team and no collision, and it plays no part in navigation.
 *
 * THE BODIES ARE THE WAR ARCHER'S, Sparrow in her Rogue skin (`ACataclysmArcherCharacter`), the owner's "have them use
 * the war creature models" (2026-12-11). Three a section, twelve in all, the coordinating session's ruling of
 * 2026-12-12 until their drawing cost is measured. Seated, each is sunk `RiseCm` into the bank and plays the Archer's
 * `idle`; standing, each rises to the bank's top over `StandUpSeconds` and plays `RMB_Drawback`, the bow drawn, held on
 * its last pose. Without the ParagonSparrow pack the bodies have no mesh and nothing is drawn of them; their places and
 * their rising are still kept, which is what the tests read.
 *
 * NOT SAVED: the stands hold no state worth saving. A section stands only during a Volley's warning.
 */
UCLASS()
class CATACLYSM_API ACataclysmArenaStands : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmArenaStands();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * The section over quarter `Over` of the colosseum `Floor`, its bank drawn with `Material` (the floor's walls'), or
	 * null with no world. Its actor stands at the colosseum's centre, unturned; its bank and its bodies are placed round
	 * the wall from there.
	 */
	static ACataclysmArenaStands* Raise(UWorld* World, const ACataclysmDungeonFloor& Floor, ECataclysmArenaQuarter Over,
										UMaterialInterface* Material);

	/** The quarter of the sand it stands over, which it fires on. */
	ECataclysmArenaQuarter Over() const { return Quarter; }

	/** Its army stands and raises its bows: the warning that it is about to fire. Again while standing does nothing. */
	void StandUp();

	/** Its army sits again: after it fires, or when the attack it warned of is given up. */
	void SitDown();

	bool IsStanding() const { return bStanding; }

	/** How far its bodies have risen: 0 seated, 1 standing on the bank's top. Moves over `StandUpSeconds` each way. */
	float RaisedFraction() const { return Raised; }

	/** How many times it has stood up. Read by tests. */
	int32 TimesStood() const { return Stood; }

	/** Its bodies, `BodiesPerSection` of them. */
	TArray<USkeletalMeshComponent*> Bodies() const;

	/**
	 * Where its arc begins and ends, as angles round the colosseum's centre on the ellipse of the wall's inner face,
	 * in degrees from plus X towards plus Y, 0 to 360: a point at angle A is (HalfLength cos A, HalfWidth sin A).
	 */
	float FromDegrees() const { return From; }
	float ToDegrees() const { return To; }

	/**
	 * The arc of the quarter `Over`, before any west end: east-south 0 to 90, west-south 90 to 180, west-north 180 to
	 * 270, east-north 270 to 360. A western quarter's arc is then cut at `WestEndAngleDegrees`.
	 */
	static void ArcOf(ECataclysmArenaQuarter Over, double HalfLengthCm, float& OutFromDegrees, float& OutToDegrees);

	/** The angle on the inner face's ellipse where it is `WestEndCm` west of the centre, south of the X axis: 120. */
	static float WestEndAngleDegrees(double HalfLengthCm);

	/** "None on the wall west of 12 m west of the centre": the proposal's figure. */
	static constexpr float WestEndCm = 1200.0f;

	/** Three bodies a section, twelve in all: the coordinating session's ruling of 2026-12-12, until measured. */
	static constexpr int32 BodiesPerSection = 3;

	/** How far the bank reaches out from the wall's outer face. A judgement of slice L2: room for one row. */
	static constexpr float DepthCm = 300.0f;

	/** How far a seated body is sunk into the bank. A judgement of slice L2: a third of a standing body. */
	static constexpr float RiseCm = 60.0f;

	/** How long standing up or sitting down takes. A judgement of slice L2, short beside the Volley's 3.0 s warning. */
	static constexpr float StandUpSeconds = 0.4f;

	/** The Archer's idle while seated, and its bow drawn while standing: read from the pack on disk 2026-12-12. */
	static const TCHAR* SeatedClipName;
	static const TCHAR* StandingClipName;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Arena")
	TObjectPtr<UProceduralMeshComponent> Drawn;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Arena")
	TArray<TObjectPtr<USkeletalMeshComponent>> BodyMeshes;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> SeatedClip;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StandingClip;

private:
	/** Puts each body at its place, sunk by `RiseCm` times what it has yet to rise. */
	void PlaceBodies();

	/** Plays `Clip` on every body that has a mesh. */
	void PlayOnEveryBody(UAnimSequence* Clip, bool bLooping);

	ECataclysmArenaQuarter Quarter = ECataclysmArenaQuarter::EastNorth;
	float From = 0.0f;
	float To = 0.0f;
	bool bStanding = false;
	float Raised = 0.0f;
	int32 Stood = 0;

	/** Where each body's feet stand when it is standing, in world space, and the way it faces. */
	TArray<FVector> StandingAt;
	TArray<FRotator> Facing;
};
