// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmGroundSolid.h"
#include "GameFramework/Actor.h"
#include "Math/RandomStream.h"
#include "CataclysmOpenGround.generated.h"

class ACataclysmDungeonFloor;
class UBoxComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPostProcessComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FCataclysmFloorPlan;
struct FMeshDescription;
struct FMeshUVChannelInfo;
enum class ECataclysmDungeonPlace : uint8;

/** The light of a ground that has one of its own. The level's sun and sky take it on while such a ground stands, and the level's fog is put out. */
struct FCataclysmGroundLight
{
	float Sun = 0.0f;
	FLinearColor SunColour = FLinearColor::White;

	/** THE LEVEL'S SKY IS LIT BY THIS SAME SUN: what it gives grows with both numbers, so a weaker sun asks for a stronger sky. */
	float Sky = 0.0f;
	FLinearColor SkyColour = FLinearColor::White;

	/** THE SHARE OF THE SKY THAT WALLS DO NOT TAKE AWAY. */
	float IntoTheShade = 0.0f;

	/** Where the sun's light goes: down, away from the camera and to the right, so shadows lie beside what stands. */
	FVector SunGoes = FVector(0.24, 0.62, -0.75);
};

/** How many models a kind of piece has, how fine each one is, and its grey. */
struct FCataclysmGroundPieceKind
{
	/** Models. Each is an instanced component of its own with a grey of its own, so each is drawn by itself. */
	int32 Forms = 0;

	/** Squares along each side of the box the model is made from: 12 times its square is the model's triangles. */
	int32 Squares = 0;

	bool bCastsShadow = false;

	float Grey = 0.2f;

	int32 Triangles() const { return 12 * Squares * Squares; }
};

/**
 * What a floor whose ground ends at an open edge (`FCataclysmFloorPlan::HasOpenEdge`) has beside its walked ground: the
 * edge no body passes, the surface the cursor finds past it, the solid things, and everything that is drawn. A town over
 * the Void's depth (`ACataclysmTownGround`), War's field with its trenches (`ACataclysmFieldGround`) and Demonic's islands in
 * lava (`ACataclysmIslandGround`) say which pieces stand where; the rest is here.
 *
 * AN ACTOR OF ITS OWN, raised by `ACataclysmDungeonFloor::Build` for such a floor and destroyed for any other, so no other
 * floor carries an empty component of it. The ground one stands on is the floor's own `Ground`, one block a cell as on
 * every carved floor, not drawn here: navigation, the creatures' search for their ground and everything else that reads
 * that component works without knowing such a floor.
 *
 * GREY, AND WITH AS MANY PIECES AND TRIANGLES AS THE FINISHED PLACE IS EXPECTED TO HAVE, so its frame times say what the
 * finished one will cost. The shapes are boxes made here in code. A place that has its own look says so piece by piece
 * (`OwnModel`, `OwnLook`), and what it says nothing of stays grey.
 *
 * EVERY COMPONENT IS FIXED IN PLACE (`PiecesMobility`), which is one word to change.
 */
UCLASS(Abstract, NotBlueprintable)
class CATACLYSM_API ACataclysmOpenGround : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmOpenGround();

	/** Whether the pieces may move. None does. */
	static constexpr EComponentMobility::Type PiecesMobility = EComponentMobility::Static;

	/** How far below the ground the aiming surface lies, so a character on the ground never stands on it. */
	static constexpr float AimSurfaceBelowCm = 2.0f;
	static constexpr float AimSurfaceThickCm = 20.0f;

	/** How far past the grid the aiming surface reaches: more than the camera sees from the outermost cell. */
	static constexpr float AimSurfaceMarginCm = 4000.0f;

	/** The tallest thing that may stand between the camera and walked ground. */
	static constexpr float LowCm = 85.0f;

	/** The profile of the edge, the one the game's pits have: it stops bodies, and a shot passes it. */
	static const FName EdgeProfile;

	/** The one material slot of a model made in code. */
	static const FName MaterialSlot;

	/** The slot of its level top, where that has a look of its own. */
	static const FName UpperSlot;

	/** HOW LARGE A PICTURE LIES ON THE TRIANGLES OF `Slot`: centimetres for one whole picture, by its channels. 0 where the shape gives no place in a picture. */
	static FMeshUVChannelInfo DensityOf(const FMeshDescription& Shape, const FName& Slot);

	/**
	 * A model out of corners and triangles made in code, for as long as `Owner` lives. No collision. Null when it fails. With `Upper`
	 * the shape's second group of triangles, of the slot `UpperSlot`, wears that.
	 */
	static UStaticMesh* BuildModel(UObject* Owner, const FMeshDescription& Shape, UMaterialInterface* Material,
									UMaterialInterface* Upper = nullptr);

	/**
	 * Models out of shapes made in code, all at once and on several threads: the fast way, for ground that is made anew for every floor. No collision, one slot, and
	 * no shadow or distance field that would need a long build. `Look` may be null when the component brings one.
	 */
	static void BuildModels(UObject* Owner, TConstArrayView<TUniquePtr<FMeshDescription>> Shapes, UMaterialInterface* Look, TArray<UStaticMesh*>& Models);

	/** Runs `Do(CellX, CellY)` for every cell of `Cells` on several threads. */
	static void ForEachCell(const FIntRect& Cells, TFunctionRef<void(int32, int32)> Do);

	/**
	 * The pieces' actor for `Floor`: `Standing` emptied, when the last floor was a place of the same kind, so the models
	 * made for it are kept; otherwise a new one, and `Standing` is destroyed. The caller adds the edge's pieces to `Edge`
	 * and then calls `Fill`. Null for a floor whose ground ends at rock.
	 */
	static ACataclysmOpenGround* Raise(UWorld* World, const ACataclysmDungeonFloor& Floor, ACataclysmOpenGround* Standing);

	/**
	 * What the first floor of such a place reads from the disk, or nothing for a place that is carved or names none. The Void's town needs about a second
	 * for its files, so they are asked for while nobody waits: `ReadAheadFor`.
	 */
	static TArray<FString> FilesOf(ECataclysmDungeonPlace Place);

	/** Begins to read them in the background. Asked where a dungeon stands that the player may walk next, and when one is walked. */
	static void ReadAheadFor(ECataclysmDungeonPlace Place);

	/** Puts up everything but the edge, from the floor's plan and its seed. */
	void Fill(const ACataclysmDungeonFloor& Floor, UMaterialInterface* Grey);

	/** How many pieces of a kind stand, and how many triangles all pieces together have. Read by tests and the log. */
	int32 PiecesOfKind(int32 Kind) const;
	int64 TriangleCount() const;

	virtual void Destroyed() override;

	/** The middle of a place on the plan, in centimetres from the middle of the floor; `CellsX` counts from the grid's corner. */
	static FVector FromTheMiddle(const FCataclysmFloorPlan& Plan, double CellsX, double CellsY);

	/** Whether walked ground lies straight behind these cells, seen from the camera, which looks along +X. */
	static bool HidesWalkedGround(const FCataclysmFloorPlan& Plan, const FIntRect& Cells);

	/** The unseen edge, a block along every side where walked ground ends. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Edge;

	/** What stops bodies and shots, unseen: the drawn pieces have no collision. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Solids;

	/**
	 * What stops a body on walked ground: with the height of a metre and more a shot too, below it a body only. Both are known to the navigation. Only a ground that
	 * asked for them has them (`MakeTheStops`).
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> HighStops;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> LowStops;

	/**
	 * A flat unseen box under the whole floor. It answers the cursor past the edge, and a body that got past the edge
	 * stands on it rather than falling. Not a WorldStatic object and unknown to the navigation: nothing walks on it by
	 * its own path and no effect is laid on it.
	 */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UBoxComponent> AimSurface;

protected:
	/** The engine's cube and the models made here are 100 cm a side, so a scale of one is a metre. */
	static constexpr float UnitCm = 100.0f;

	/** What `Place` fills: where each piece stands. GATHERED FIRST and given to each component in one call. */
	struct FPlaces
	{
		FPlaces(const ACataclysmOpenGround& InGround, int32 Seed);

		/** One piece of a kind, in a form drawn by chance. */
		void Put(int32 Kind, const FVector& Middle, const FVector& Size, const FRotator& Turn);

		/** One piece of a kind in the form named. */
		void PutForm(int32 Kind, int32 Form, const FVector& Middle, const FVector& Size, const FRotator& Turn);

		/** An unseen block that stops bodies and shots. */
		void Stop(const FCataclysmGroundSolid& Solid);

		static FRotator Yaw(double Degrees) { return FRotator(0.0, Degrees, 0.0); }

		FRandomStream Stream;
		TArray<TArray<FTransform>> Placed;
		TArray<FTransform> Stops;

	private:
		const ACataclysmOpenGround& Ground;
	};

	/** The kinds of piece this place is drawn with. */
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const PURE_VIRTUAL(ACataclysmOpenGround::Kinds, return {};);

	/** A model's points are moved by this: 0 for a plain box. `At` is a point of the unit cube, -0.5 to 0.5. */
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const { return At; }

	/** The finished model of a piece, 100 cm to a scale of one, or null for the box shaped by `Shaped`. */
	virtual UStaticMesh* OwnModel(int32 Kind, int32 Form) { return nullptr; }

	/** The finished material of a piece, or null for its grey. */
	virtual UMaterialInterface* OwnLook(int32 Kind, int32 Form) { return nullptr; }

	/** Called when the pieces stand: what a place draws beside them, made for this one floor. */
	virtual void RaiseMore(const FCataclysmFloorPlan& Plan) {}

	/** Triangles of what `RaiseMore` made. */
	virtual int64 MoreTriangles() const { return 0; }

	/** A part of this floor only: fixed in place, no collision, unknown to the navigation. */
	UStaticMeshComponent* Stand(UStaticMesh* Model, UMaterialInterface* Look, const FVector& At, const FVector& Size, bool bCastsShadow);

	/** How a kind of what is sown is seen. */
	struct FSownSeen
	{
		/** How far away it is still drawn, or 0 for always. */
		int32 DrawnToCm = 0;

		/** Most are smaller than a hand and need none, and what moves would draw its shadow anew in every frame. */
		bool bCastsShadow = false;
	};

	/**
	 * What lies about by the hundred, in place of the last floor's. `Places` by kind and then by form, counted from `Corner`; `SownLooks` has what each kind wears, and a
	 * kind without a look is not put up. `Shape` is asked once for each form.
	 * Answers with how many there are of each kind.
	 */
	FString Sow(TConstArrayView<TArray<TArray<FTransform>>> Places, const FVector& Corner, TFunctionRef<void(int32, int32, FMeshDescription&)> Shape, TFunctionRef<FSownSeen(int32)> SeenAs);

	/** Makes `HighStops` and `LowStops`. Only in a constructor. */
	void MakeTheStops();

	/** What is low or stands on walked ground (`FCataclysmGroundSolid::IsAStopOfItsOwn`), in place of the last floor's. What is low is put up as high as `LowStopsAreCm`. */
	void PutUpTheStops(TConstArrayView<const FCataclysmGroundSolid*> Blocked);

	/**
	 * The finished pieces, in place of the last floor's: `Places` by the rows of the ground's own table. `Make` is asked for a row's part when a floor has the first of
	 * it, and answers null where its model is missing. Answers with how many rows are.
	 */
	int32 PutUpTheRows(TConstArrayView<TArray<FTransform>> Places, TFunctionRef<UInstancedStaticMeshComponent*(int32)> Make);

	/** A part for one row, without collision and unknown to the navigation. Drawn from any distance where `DrawnToCm` is 0. */
	UInstancedStaticMeshComponent* MakeARow(const FString& Name, UStaticMesh* Model, bool bCastsShadow, int32 DrawnToCm = 0);

	/** A part for each row of the ground's table, null until a floor has such a piece; kept for the next floor. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PieceParts;

	/** Gives the level this light until the last ground with a light of its own goes. May be asked again with another. */
	void PutUpTheLight(const FCataclysmGroundLight& Light);

	/** The parts of what is sown, with the kind of each, and every kind's shapes and looks, which the next floor wears again. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SownParts;
	TArray<uint8> SownKinds;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> SownModels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> SownLooks;

	/** Says where every solid block and every drawn piece stands. */
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const PURE_VIRTUAL(ACataclysmOpenGround::Place, );

	/** For the log. */
	virtual const TCHAR* PlaceName() const { return TEXT("Open ground"); }

private:
	void PutTheLevelsLightBack();

	/** Holds for the whole level while this ground stands, and goes with it. Only a ground with a light of its own has it. */
	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Shade;

	/** The drawn pieces' components, `Forms` for each kind in the kinds' order. Made by the first `Fill`. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Drawn;

	/** The first of a kind's components in `Drawn`. */
	int32 FirstForm(int32 Kind) const;

	/** Makes the models and their components, once. */
	void MakeTheForms(UMaterialInterface* Grey);

	/** A box shaped for its kind. No collision. */
	UStaticMesh* MakeModel(int32 Kind, int32 Form, int32 Squares, UMaterialInterface* Material);

	/** A new component of this actor that is only instances of one mesh, fixed in place and unknown to the navigation. */
	UInstancedStaticMeshComponent* AddPieces(const FName& Name, UStaticMesh* Mesh);
};
