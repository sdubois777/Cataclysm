// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmFloorPlan.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmTownStanding.h"
#include "CataclysmTownGround.generated.h"

class ADirectionalLight;
class AExponentialHeightFog;
class ASkyLight;
class UInstancedStaticMeshComponent;
class UMaterialParameterCollection;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPostProcessComponent;
class UStaticMesh;
class UStaticMeshComponent;
struct FCataclysmTownSown;

/** The light of the Void's town. */
struct FCataclysmTownLight
{
	/** MOST OF THE LIGHT, so that whatever stands throws a shadow. Its blue is what makes brown stones grey on the screen. */
	float Sun = 2.0f;
	FLinearColor SunColour = FLinearColor(0.506f, 0.681f, 1.0f);

	/** THE LEVEL'S SKY IS LIT BY THIS SAME SUN: what it gives grows with both numbers, so a weaker sun asks for a stronger sky. It is blue already, so its colour takes blue away. */
	float Sky = 5.8f;
	FLinearColor SkyColour = FLinearColor(1.0f, 0.462f, 0.249f);

	/** THE SHARE OF THE SKY THAT WALLS DO NOT TAKE AWAY: all of it, chosen from three on 2027-01-01 together with the harder shadow of a weaker sky. Without it the ground at their feet is nearly black, and so is whatever stands there; a body's shadow in the open stays as dark as it is. */
	float IntoTheShade = 1.0f;
};

/** The Void's town: its ground with a torn edge, its houses and walls, and what holds it over the depth. */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmTownGround : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	ACataclysmTownGround();

	virtual void Tick(float Seconds) override;

	/** How far below the ground the bottom of the depth lies. */
	static constexpr float DepthBelowCm = 1900.0f;

	/** Every solid thing of a town, in the order it is put up. No world is asked. */
	static TArray<FCataclysmTownSolid> SolidsOf(const FCataclysmFloorPlan& Plan);

	/** How many pieces of a kind stand. */

	/** What lies, grows and hangs about the town, shown or not: what lies on the ground, the clods of the torn side, and what hangs over the depth with the dust. */
	void ShowTheSown(bool bLying, bool bClods, bool bHanging);

	/** Whether a part is one of those. */
	bool IsSown(const UInstancedStaticMeshComponent& Part) const;

	/** How far away the small things are still drawn. */
	static constexpr int32 SownDrawnToCm = 7000;

	/** The houses with their heaps, what is the chapel's stone, and the arms with what grows, shown or not. */
	void ShowThePieces(bool bHouses, bool bChapel, bool bArms);

	/** Whether the arms lay their shadow on what is beside them. */
	void LetTheArmsCastShadows(bool bCast);

	/** How many of them stand: fewer than `GetStanding` says where a model is missing. */
	int32 PiecesUp() const;

	/** What stands on this floor, and where. */
	const FCataclysmTownStanding& GetStanding() const { return Standing; }

	/** What stops a body on walked ground: with the height of a metre and more a shot too, below it a body only. Both are known to the navigation. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> HighStops;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> LowStops;

	/** The materials and models that the first town of a game reads from the disk, with their pictures: for who wants them read ahead (`FCataclysmReadyAssets::LoadAhead`). */
	static TArray<FString> Files();

	/** What a town's light is from now on, and puts it up where a town stands. */
	static void SetTheLight(UWorld* World, const FCataclysmTownLight& Light);

	/** How long the ground of the last floor took to raise, all together. */
	float RaisedInMs() const { return RaisedMs; }

	/** The parts of the ground, and the torn side and the bottom of the depth: for who measures what each costs. */
	TConstArrayView<TObjectPtr<UStaticMeshComponent>> GroundParts() const { return Grounds; }
	TConstArrayView<TObjectPtr<UStaticMeshComponent>> SideParts() const { return Sides; }
	TConstArrayView<TObjectPtr<UStaticMeshComponent>> DepthParts() const { return Bottom; }

	/** The looks of the ground, of its torn side and of the depth, or null where the material is missing. */
	UMaterialInstanceDynamic* LookOf(int32 Which) const { return Looks.IsValidIndex(Which) ? Looks[Which].Get() : nullptr; }

	virtual void Destroyed() override;

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override;
	virtual FVector Shaped(int32 Kind, int32 Form, const FVector& At) const override;
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual void RaiseMore(const FCataclysmFloorPlan& Plan) override;
	virtual int64 MoreTriangles() const override { return SoilTriangles + PieceTriangles; }
	virtual const TCHAR* PlaceName() const override { return TEXT("Town"); }

private:
	UStaticMeshComponent* Stand(UStaticMesh* Model, UMaterialInterface* Look, const FVector& At, const FVector& Size, bool bCastsShadow);
	void Sow(const FCataclysmTownSown& Sown, const FVector& Corner);
	void PutUpThePieces();
	void PutUpTheLight(UWorld& World);
	void PutTheLevelsLightBack();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Grounds;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Sides;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Bottom;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Looks;

	/** The parts of what is sown, with the kind of each (`ECataclysmTownSown`), and every kind's shapes and looks, which the next floor wears again. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SownParts;
	TArray<uint8> SownKinds;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> SownModels;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInterface>> SownLooks;

	/** Worked out by `Place`, the first thing a floor's raising does. */
	mutable FCataclysmTownStanding Standing;

	/** A part for each row of `CataclysmTownPieces`, null until a floor has such a piece; kept for the next floor. And their looks, by `ECataclysmTownPieceLook`. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PieceParts;

	UPROPERTY(Transient)
	TMap<uint8, TObjectPtr<UMaterialInstanceDynamic>> PieceLooks;

	/** Where the eyes are told of the player's place, held so that no frame looks for it by its name. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialParameterCollection> PlayersPlace;

	int64 PieceTriangles = 0;
	int64 SoilTriangles = 0;
	float RaisedMs = 0.0f;

	/** Holds for the whole level while this town stands, and goes with it. */
	UPROPERTY(Transient)
	TObjectPtr<UPostProcessComponent> Shade;
};
