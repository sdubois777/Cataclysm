// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "CataclysmTownGround.generated.h"

class ACataclysmDungeonFloor;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UStaticMesh;

/** One solid thing of a town: a turned box that stops bodies and shots. */
struct FCataclysmTownSolid
{
	/** What it is, as the cells it stands on say. */
	ECataclysmTownCell Kind = ECataclysmTownCell::House;

	/** The middle of its foot, in centimetres from the middle of the floor. */
	FVector Foot = FVector::ZeroVector;

	/** Its length, width and height in centimetres. */
	FVector Size = FVector::ZeroVector;

	float YawDegrees = 0.0f;

	/** Whether it stands between the camera and ground one can walk on, and is therefore kept low. */
	bool bLow = false;
};

/** What a grey piece stands for: the parts the finished town will have, `docs/DECISIONS.md` 2026-12-23. */
enum class ECataclysmTownPiece : uint8
{
	Ground,
	/** The torn side of the ground, where the depth begins. */
	TornEdge,
	House,
	/** Walls, ruins, tombs and columns. */
	Masonry,
	/** What the Void holds the ground with. */
	Arm,
	Eye,
	/** A cart, a crate, a lamp. */
	Thing,
	Rubble,
	/** A piece of ground drifting in the depth. */
	Drift,
	/** The fountain and the chapel's corners. */
	Large,
	CityBelow,
	Count,
};

/** How many models a kind of piece has, and how fine each one is. */
struct FCataclysmTownPieceKind
{
	/** Models. Each is an instanced component of its own with a grey of its own, so each is drawn by itself. */
	int32 Forms = 0;

	/** Squares along each side of the box the model is made from: 12 times its square is the model's triangles. */
	int32 Squares = 0;

	bool bCastsShadow = false;

	int32 Triangles() const { return 12 * Squares * Squares; }
};

/**
 * What a town floor has beside its walked ground: the edge no body passes, the surface the cursor finds over the depth,
 * the solid houses and walls, and everything that is drawn.
 *
 * AN ACTOR OF ITS OWN, raised by `ACataclysmDungeonFloor::Build` for a town and destroyed for any other floor, so no
 * other floor carries an empty component of it. The ground one stands on is the floor's own `Ground`, one block a cell as
 * on every carved floor, not drawn here: navigation, the creatures' search for their ground and everything else that
 * reads that component works without knowing a town.
 *
 * GREY, AND WITH AS MANY PIECES AND TRIANGLES AS THE FINISHED TOWN IS EXPECTED TO HAVE, so its frame times say what the
 * finished one will cost. The shapes are boxes made here in code.
 *
 * EVERY COMPONENT IS FIXED IN PLACE (`PiecesMobility`), which is one word to change.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmTownGround : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmTownGround();

	/** Whether the town's pieces may move. None does. */
	static constexpr EComponentMobility::Type PiecesMobility = EComponentMobility::Static;

	/** How far below the ground the aiming surface lies, so a character on the ground never stands on it. */
	static constexpr float AimSurfaceBelowCm = 2.0f;
	static constexpr float AimSurfaceThickCm = 20.0f;

	/** How far past the grid the aiming surface reaches: more than the camera sees from the outermost cell. */
	static constexpr float AimSurfaceMarginCm = 4000.0f;

	/** The tallest thing that may stand between the camera and walked ground. */
	static constexpr float LowCm = 85.0f;

	/** How far the drawn ground may reach past the last place one can stand. */
	static constexpr float TornReachCm = 60.0f;

	/** The profile of the edge, the one the game's pits have: it stops bodies, and a shot passes it. */
	static const FName EdgeProfile;

	/**
	 * The town's actor for `Floor`: `Standing` emptied, when the last floor was a town too, so the models made for it are
	 * kept; otherwise a new one. The caller adds the edge's pieces to `Edge` and then calls `Fill`.
	 */
	static ACataclysmTownGround* Raise(UWorld* World, const ACataclysmDungeonFloor& Floor, ACataclysmTownGround* Standing);

	/** Puts up everything but the edge, from the floor's plan and its seed. */
	void Fill(const ACataclysmDungeonFloor& Floor, UMaterialInterface* Grey);

	/** Every solid thing of a town, in the order it is put up. No world is asked. */
	static TArray<FCataclysmTownSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/** How many models each kind has and how fine they are. */
	static const FCataclysmTownPieceKind& KindOf(ECataclysmTownPiece Piece);

	/** How many pieces of a kind stand, and how many triangles all pieces together have. Read by tests and the log. */
	int32 PieceCount(ECataclysmTownPiece Piece) const;
	int64 TriangleCount() const;

	/** The unseen edge, a block along every side where walked ground ends. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Edge;

	/** What stops bodies and shots, unseen: the drawn pieces have no collision. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Solids;

	/**
	 * A flat unseen box under the whole floor. It answers the cursor over the depth, and a body that got past the edge
	 * stands on it rather than falling. Not a WorldStatic object and unknown to the navigation: nothing walks on it by
	 * its own path and no effect is laid on it.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UBoxComponent> AimSurface;

private:
	/** The drawn pieces' components, `Forms` for each kind in the kinds' order. Made by the first `Fill`. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Drawn;

	/** The first of a kind's components in `Drawn`. */
	static int32 FirstForm(ECataclysmTownPiece Piece);

	/** Makes the models and their components, once. */
	void MakeTheForms(UMaterialInterface* Grey);

	/** A new component of this actor that is only instances of one mesh, fixed in place and unknown to the navigation. */
	UInstancedStaticMeshComponent* AddPieces(const FName& Name, UStaticMesh* Mesh);
};
