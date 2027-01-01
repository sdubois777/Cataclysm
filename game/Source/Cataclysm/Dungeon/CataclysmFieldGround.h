// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFieldPieces.h"
#include "Dungeon/CataclysmFieldSoil.h"
#include "Dungeon/CataclysmFieldStanding.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "CataclysmFieldGround.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMeshComponent;

/** The light of War's field, as the strip of 2026-12-31 found it: ground in the sun 84 of 255 on the screen, a body's shadow 46. */
struct FCataclysmFieldLight : FCataclysmGroundLight
{
	FCataclysmFieldLight();
};

/**
 * War's battlefield: its mud with its trenches and banks (`FCataclysmFieldSoil`), what is sown on it (`FCataclysmFieldSown`), and the finished pieces that stand and lie
 * on it with the blocks that stop a body (`FCataclysmFieldStanding`, `CataclysmFieldPieces`), its fires and its light. `docs/War_Field_Plan.md`.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmFieldGround : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	/** The highest a drawn thing rises above ground that is walked on. */
	static constexpr float MostOnWalkedGroundCm = 22.0f;

	ACataclysmFieldGround();

	/** Once a frame, only for its fires: their four lamps are where the player is. */
	virtual void Tick(float Seconds) override;

	/** How many pieces of a kind stand, and how many of all kinds. */
	int32 PieceCount(ECataclysmFieldPieceKind Kind) const;
	int32 PiecesUp() const;

	/** What is set down on this floor and where, with the blocks that stop a body. */
	const FCataclysmFieldStanding& GetStanding() const { return Standing; }

	/** The materials that the first field of a game reads from the disk, with their pictures. */
	static TArray<FString> Files();

	/** What a field's light is from now on, and puts it up where one stands. */
	static void SetTheLight(UWorld* World, const FCataclysmFieldLight& Light);

	/** How far away the small things are still drawn. */
	static constexpr int32 SownDrawnToCm = 7000;

	/** How long the ground of the last floor took to raise, all together. */
	float RaisedInMs() const { return RaisedMs; }

	/** For who measures what each costs: the parts of the ground, the pieces, and what is sown, clods or the rest. */
	TConstArrayView<TObjectPtr<UInstancedStaticMeshComponent>> GetPieceParts() const { return PieceParts; }
	TConstArrayView<TObjectPtr<UStaticMeshComponent>> GroundParts() const { return Grounds; }
	TArray<UInstancedStaticMeshComponent*> SownPartsOf(bool bClods) const;

	/** What the ground wears, or null where the material is missing. */
	UMaterialInstanceDynamic* GroundLook() const { return Look; }

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override;
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const override;
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual void RaiseMore(const FCataclysmFloorPlan& Plan) override;
	virtual int64 MoreTriangles() const override { return SoilTriangles + PieceTriangles; }
	virtual const TCHAR* PlaceName() const override { return TEXT("War field"); }

private:
	/** Puts up every piece, every block that stops a body, and the fires with their lamps. */
	void PutUpThePieces(const FVector& Corner);

	/** Worked out by `Place`, the first thing a floor's raising does: what stands on the mud has to know how high it lies. The soil is let go when the floor is up. */
	mutable FCataclysmFieldStanding Standing;
	mutable FCataclysmFieldMarks Marks;
	mutable TSharedPtr<FCataclysmFieldSoil> Soil;
	mutable double Began = 0.0;
	mutable double Worked = 0.0;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Grounds;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Look;

	FCataclysmFieldFires Fires;

	int64 SoilTriangles = 0;
	int64 PieceTriangles = 0;
	float RaisedMs = 0.0f;
};
