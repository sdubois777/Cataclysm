// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/CataclysmOpenGround.h"
#include "Dungeon/CataclysmVillageFile.h"
#include "GameFramework/Actor.h"
#include "CataclysmVillageGround.generated.h"

class UBoxComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class ULocalLightComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UStaticMesh;
class UStaticMeshComponent;
class UTexture2D;
struct FConvexVolume;

/** Tufts of dead grass and fine stones, each in the piece of the floor it stands in. */
struct FCataclysmVillageSown
{
	/** Pieces a side, and for each piece (X first) where its tufts and its stones stand, from the floor's corner. */
	int32 PiecesASide = 0;
	TArray<TArray<FTransform>> Tufts;
	TArray<TArray<FTransform>> Stones;

	int32 TuftCount() const;
	int32 StoneCount() const;
};

/**
 * ONE FLOOR OF DEATH'S SILENT VILLAGE IN THE WORLD: a haunted village at night, read from a baked file (`FCataclysmVillageFile`).
 * FIRST PART, 2026-12-30: it can be seen, walked through and measured; `Cataclysm.DeathVillage 41 yes` in the sandbox raises it
 * alone, without enemies or stairs. SINCE 2026-12-31 two in three of Death's ordinary dungeons are played through it
 * (`ACataclysmVillagePlace` raises it under a dungeon's floor). No sounds. The lava islands are its measure (`ACataclysmIslandGround`).
 *
 * WHAT STANDS. The land in 64 parts with the open graves left out; every piece as an instance of its model
 * (`tools/generate_village.py`, `/Game/Models/Village`); tufts of dead grass and fine stones in pieces of 16 m, drawn within 30 m;
 * mist that lies only below the walked ground (a height fog with a sharp upper side); the moon, a cold sky, the one lit window
 * and the candles.
 * UNSEEN: a block under every walked cell (bodies stand on it and the navigation is made from it), a thin block along every side
 * where walked ground ends (the profile of the game's pits: it stops bodies and a shot passes), a block for everything on walked
 * ground that a body goes round, and a flat box under all of it that answers the cursor.
 *
 * A PIECE WHOSE MODEL IS MISSING IS SAID IN THE LOG, ONCE, AND LEFT OUT; the same for a material. Nothing stops.
 *
 * THE PLAN'S X IS THE WORLD'S X (up the screen: the camera looks along it) and its Y the world's Y. A piece that the plan turns
 * by `turn` on the screen has a yaw of minus that: `tools/models/village_export.py` writes the models for it.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmVillageGround : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmVillageGround();

	/** Where the floor's corner lies in the sandbox: half a kilometre before its own floor, the village's middle on the X axis. */
	static FVector SandboxCorner(const FCataclysmVillageFile& File);

	/** The land is drawn in parts of so many of its squares a side: 34 m. And tufts stand in pieces of so many metres. */
	static constexpr int32 SquaresAPart = 68;
	static constexpr float SownPieceM = 16.0f;

	/**
	 * Tufts and stones are drawn as far as this (`village_land.TUFT_REACH`): a piece of them whole, or not. The engine measures
	 * to a piece's middle, so a piece is drawn as far as this and half its own width across the corners more.
	 */
	static constexpr float SownReachCm = 3000.0f;
	static float SownDrawnToCm() { return SownReachCm + SownPieceM * 100.0f * 0.7072f; }

	/**
	 * TUFTS: a place for one every so many metres each way, taken with so much chance (3.5 a square metre), which rises and falls
	 * by so much over 6 m; on walked ground so many of them stand, and so much lower, and fewer the more feet wore the earth.
	 * None in mud, on churned earth, on the road, where something is built or in an open grave. The drawing has a place every
	 * 0.6 m; the order of 2026-12-30 asks for ground that reads as frozen grass from the game's camera.
	 */
	static constexpr float TuftEveryM = 0.3f;
	static constexpr float TuftChance = 0.32f;
	static constexpr float TuftChanceSwings = 0.60f;
	static constexpr float TuftsOnWalked = 0.5f;
	static constexpr float TuftLowerOnWalked = 0.6f;
	static constexpr float TuftsLostToWear = 0.85f;
	static constexpr float NoTuftInMud = 0.12f;
	static constexpr float NoTuftOnChurned = 0.3f;
	static constexpr float NoTuftOnTheRoad = 0.3f;

	/** A tuft stands 16 to 46 cm high and its model 30; none where the land lies deeper than this, in metres. */
	static constexpr float TuftModelCm = 30.0f;
	static constexpr float NothingBelowM = -2.5f;

	/** FINE STONES larger than a hand: so many a square metre (0.83 of all sizes, 7.4 in 100 of them larger), 7 to 17 cm, the model 10. */
	static constexpr float StonesASquareMetre = 0.061f;
	static constexpr float StoneModelCm = 10.0f;

	/** The unseen blocks: how thick the block under a walked cell and the edge are, and how high the edge stands, in cm. */
	static constexpr float GroundThickCm = 20.0f;
	static constexpr float EdgeThickCm = 20.0f;
	static constexpr float EdgeHighCm = 300.0f;

	/** THE MOON stands 38 degrees over the horizon and its light goes to the lower right of the picture (`village_draw.MOON_LOW`). */
	static FVector MoonGoes() { return FVector(-0.700, 0.362, -0.616); }

	/**
	 * The same over a floor that was turned by so many quarters (`FCataclysmVillageFile::Turn`): the moon goes round with the
	 * floor, so that the frost, which was baked for where its shade lies, still lies in the shade. The coordinating session,
	 * 2026-12-31.
	 */
	static FVector MoonGoesOver(int32 Quarters) { return MoonGoes().RotateAngleAxis(90.0 * Quarters, FVector::UpVector); }

	/**
	 * THE NIGHT THAT WAS ACCEPTED on 2026-12-30 from the small scene's second run (`village-small-2`: lit frost came to about
	 * (95, 99, 107) of 255 for (92, 96, 100)): a moon of 0.52 and a sky light of 25.1. THE SKY LIGHT IS A PICTURE OF THE SKY,
	 * WHICH THE MOON LIGHTS, so it is weak by itself under so weak a moon and its number is large; its colour takes the sky's
	 * blue away, as the dungeons' does (`tools/dungeon_light.py`). Until then: 3.25 and 14.1 of (0.72, 0.84, 1.0), which nobody
	 * had seen, scaled by the film to 0.728.
	 * `Cataclysm.VillageLight <times> [mist]` scales both.
	 */
	static constexpr float MoonIntensity = 0.52f;
	static constexpr float SkyIntensity = 25.1f;
	static FLinearColor MoonColour() { return FLinearColor(0.86f, 0.93f, 1.0f); }
	static FLinearColor SkyColour() { return FLinearColor(1.0f, 0.605f, 0.446f); }

	/**
	 * THE MIST is a height fog: as thick as `MistDensity` at `MistTopCm` under the walked ground and half as thick with every
	 * `MistHalvesEveryCm` above that, so the walked ground has under two parts in a hundred of it and land 3.5 m down is half
	 * gone. THE ENGINE'S EDITOR HOLDS THIS FALLOFF TO A TENTH OF IT; the renderer does not. Not seen when it was written.
	 */
	static constexpr float MistTopCm = -150.0f;
	static constexpr float MistHalvesEveryCm = 50.0f;
	static constexpr float MistDensity = 1.5f;
	static FLinearColor MistColour() { return FLinearColor(0.031f, 0.035f, 0.040f); }

	/**
	 * THE LANTERN OF THE SMALL SCENE, accepted on 2026-12-30, stands where the plan has candles: its light by its own curve (about
	 * 110 of 255 on the floor at 1 m, 75 at 2 m, nothing at 3.5 m), its flame 2 cm in radius and 14.5 cm over its foot. IT CASTS NO
	 * SHADOW: its six bars' shades are painted into the light itself (`M_Small_Bars`, `tools/generate_village_small.py`), narrow
	 * at its foot and wide and soft far out, which a shadow of this project's kind cannot be. It stands a quarter turn from the
	 * way it was drawn, on every floor: the bars' shades are painted for that.
	 */
	static constexpr float LanternStrength = 20.5f;
	static constexpr float LanternReachCm = 350.0f;
	static constexpr float LanternExponent = 3.0f;
	static constexpr float LanternFlameRadiusCm = 2.0f;
	static constexpr float LanternFlameHighCm = 14.5f;
	static constexpr float LanternYawDegrees = 90.0f;
	static FLinearColor LanternColour() { return FLinearColor(1.0f, 0.56f, 0.22f); }

	/** The lit window's lamps in candelas, and a pair of candles' where no lantern can stand. A judgement, not seen. */
	static constexpr float RoomCandelas = 15.0f;
	static constexpr float WindowCandelas = 60.0f;
	static constexpr float CandleCandelas = 5.0f;

	/**
	 * Raises the floor of `File` with its corner at `Corner`. `Said` tells what was put up, and what was missing. Null without a world.
	 *
	 * `bOfADungeon`: THE FLOOR OF A DUNGEON BRINGS ITS OWN GROUND, EDGE AND CURSOR'S SURFACE (`ACataclysmDungeonFloor`,
	 * `ACataclysmOpenGround`) and covers itself with the navigation's bounds, so none of those four is made here. What stands on
	 * the walked ground still stops bodies and is told to the navigation.
	 */
	static ACataclysmVillageGround* Raise(UWorld* World, const FCataclysmVillageFile& File, const FVector& Corner, FString& Said, bool bOfADungeon = false);

	/** The village that stands in a world, or null. */
	static ACataclysmVillageGround* InWorld(const UWorld* World);

	/** `Cataclysm.DeathVillage [seed] yes`: reads the seed's floor, raises it in this world and sets the player down at its gate. */
	static FString Open(UWorld* World, const TArray<FString>& Args);

	/**
	 * Makes the level's sun the moon and its sky light the night's, and hides a fog of the level's own. `Scale` multiplies both
	 * lights and the mist's brightness, `MistScale` the mist's alone. Answers how many lights it changed.
	 */
	static int32 SetTheNight(UWorld* World, float Scale, float MistScale = 1.0f);

	/**
	 * GIVES THE LEVEL ITS OWN LIGHT BACK: the sun's direction, strength and colour, the sky light's, and the level's fog, as they
	 * were before the first `SetTheNight`. The village is the one place that changes them, and a floor of halls after it must
	 * have its own sun again. Answers how many lights it put back; nothing where no night was set.
	 */
	static int32 LeaveTheNight(UWorld* World);

	/** The scale the night was last set with. */
	static float LightScale();

	/** A place of the plan, in metres, in the world; `UpCm` over the walked ground. */
	FVector WorldOf(const FVector2D& AtM, double UpCm = 0.0) const;

	const FCataclysmVillageFile& GetFile() const { return File; }

	/** Where every unseen block lies, from the floor's corner, as transforms of a cube of a metre. No world is asked. */
	static TArray<FTransform> GroundBlocksOf(const FCataclysmVillageFile& File);
	static TArray<FTransform> EdgeBlocksOf(const FCataclysmVillageFile& File);
	static TArray<FTransform> StopBlocksOf(const FCataclysmVillageFile& File);

	/** A piece set down, from the floor's corner. */
	static FTransform PlaceOf(const FCataclysmVillagePiece& Piece);

	/** A box round the floor, from under its lowest land to over its roofs, with its corner at `Corner`. */
	static FBox BoxOf(const FCataclysmVillageFile& File, const FVector& Corner);

	/** Tufts and fine stones by the rule, with chance from the floor's seed. No world is asked. */
	static FCataclysmVillageSown Sow(const FCataclysmVillageFile& File);

	/** Where the finished models and materials lie (`tools/generate_village.py`). */
	static FString AssetPath(const FString& Name);

	/** Triangles of what stands inside a view: the land's parts, the pieces, and the tufts and stones within their reach of `Eye`. */
	int64 TrianglesIn(const FConvexVolume& View, const FVector& Eye) const;

	/** Triangles of everything, and how many pieces stand. */
	int64 TriangleCount() const;
	int32 PieceCount() const;

	/** Shows or hides the mist, the tufts and stones, the pieces: for the measure of what each costs. */
	void ShowMist(bool bShown);
	void ShowSown(bool bShown);
	void ShowPieces(bool bShown);

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UStaticMeshComponent>> Land;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Pieces;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Sown;

	/** A block under every walked cell: bodies stand on it, and the navigation is made from it. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Ground;

	/** The unseen edge, a block along every side where walked ground ends. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Edge;

	/** What a body goes round on walked ground. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UInstancedStaticMeshComponent> Stops;

	/** A flat unseen box under the whole floor: it answers the cursor past the edge. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UBoxComponent> AimSurface;

	/** The mist under the walked ground, and over everything past the land. */
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<UExponentialHeightFogComponent> Mist;

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TArray<TObjectPtr<ULocalLightComponent>> Lamps;

	/**
	 * The lantern's five parts at every place where the plan has candles, each a component of its own (a floor has a handful, and
	 * the small scene's materials are not made for instances); and where those places are, in cm from the corner.
	 */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Lanterns;
	TArray<FVector> LanternFeet;

	/** The twigs of the small scene's tree, which stands where the plan has a tree on the ground one walks. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Twigs;

	/** Stands a lantern at each of these pieces' places. False, and nothing stands, when a part of it is not in this folder. */
	bool RaiseTheLanterns(const TArray<int32>& AtPieces);

	/**
	 * Stands the small scene's tree (accepted 2026-12-30: bark, and its last twigs as flat strips) at each of these pieces' places.
	 * False, and nothing stands, when a part of it is not there. `Tree` is the plan's number of the tree, from 1.
	 */
	bool RaiseTheSmallTrees(int32 Tree, const TArray<int32>& AtPieces);

	/** How much larger the small scene's tree of 7 m stands where the plan has a grown tree (8.4 to 11.8 m), and from which number the plan's trees are grown. */
	static constexpr float GrownTreeTimes = 1.5f;
	static constexpr int32 FirstGrownTree = 5;

private:
	void Fill(FString& Said);

	/** Tells a material where the floor's corner lies and gives it the picture of where frost lies. */
	void TellTheFloor(UMaterialInstanceDynamic& Look) const;
	void RaiseTheLand(TArray<FString>& Missing);
	void RaiseThePieces(TArray<FString>& Missing);
	void RaiseTheSown(TArray<FString>& Missing);
	void RaiseTheLamps();

	/** The floor's pictures for the ground's material: where frost lies, what feet and spades did, the road. */
	void MakeThePictures();

	FCataclysmVillageFile File;

	/** Whether a dungeon's floor carries it: see `Raise`. */
	bool bOfADungeon = false;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> Pictures;

	/** The ground's material and the tufts', each told this floor's pictures and where its corner lies. */
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> GroundLook;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> TuftLook;

	/** The models made here for this floor: the land's parts. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMesh>> Models;

};

/**
 * DEATH'S VILLAGE AS THE PLACE OF A DUNGEON'S FLOOR (`ECataclysmFloorLayout::DeathVillage`): what `ACataclysmOpenGround` asks of a
 * place. The floor's own blocks carry bodies and the navigation, the unseen edge stands where the walked ground ends, and this
 * raises the village itself (`ACataclysmVillageGround`) over them, from the floor the plan names, and a block on every cell of a
 * house, so that a shot stops there.
 *
 * NO PIECE OF ITS OWN: the village's models are the village's. WHEN IT GOES, the village goes and the level has its own light
 * again (`ACataclysmVillageGround::LeaveTheNight`).
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmVillagePlace : public ACataclysmOpenGround
{
	GENERATED_BODY()

public:
	/** A house stops a shot as high as this. */
	static constexpr float HouseStopsCm = 400.0f;

	/** The village that stands for the floor, or null when its file or the world was missing. */
	ACataclysmVillageGround* GetVillage() const { return Village; }

	virtual void Destroyed() override;

protected:
	virtual TConstArrayView<FCataclysmGroundPieceKind> Kinds() const override { return {}; }
	virtual void Place(const FCataclysmFloorPlan& Plan, FPlaces& Places) const override;
	virtual void RaiseMore(const FCataclysmFloorPlan& Plan) override;
	virtual int64 MoreTriangles() const override;
	virtual const TCHAR* PlaceName() const override { return TEXT("Death's village"); }

private:
	UPROPERTY(Transient)
	TObjectPtr<ACataclysmVillageGround> Village;
};
