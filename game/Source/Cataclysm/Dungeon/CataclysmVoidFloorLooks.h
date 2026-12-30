// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmVoidFloorLooks.generated.h"

class ACataclysmPlayerCharacter;
class UDecalComponent;
class UMaterialInstanceDynamic;
class UProceduralMeshComponent;
class USceneComponent;

/**
 * WHAT FOUR THINGS OF THE VOID'S DUNGEONS ARE SEEN AS, after the owner played them (2026-12-26): a chasm, the fog of the
 * dark floor a chasm leads to, a seal of the Quest dungeon (`ACataclysmHollowSeal`, in its own file) and the light that
 * takes voidlings off. Before, a chasm and a light were the faint rings of a ground that deals no damage, and a seal a
 * black disc with a bright rim.
 *
 * `tools/generate_void_dungeons.py` makes every material named here, and `tools/tests/test_void_dungeon_looks.py` holds
 * the two to the same names. EACH LOOK IS ASKED FOR AGAIN ON THE BEAT UNTIL ITS FILES ARE THERE
 * (`FCataclysmReadyAssets`): a picture may still be loading when a floor is built.
 *
 * THE ORDER ON THE FLOOR (`FCataclysmEnemyVisuals`), from below: the field of a chasm's pull with ground that hurts; the
 * pale stone under a light (`LitStoneOrder`); a chasm's hole and a seal's slab, which open in the floor (`OpenedOrder`);
 * the beam with every effect; and red warnings on top of everything. The fog is under all effects but over the floor.
 * A SEAL THAT IS SHUT IS ALSO A LIGHT, so the stone and the slab lie at one place: until 2026-12-30 they had one order
 * there, and the stone could hide the closed eye.
 */
struct CATACLYSM_API FCataclysmVoidFloorLooks
{
	static const TCHAR* const ChasmDecal;
	static const TCHAR* const ChasmPullDecal;
	static const TCHAR* const SealDecal;
	static const TCHAR* const DarkFogMaterial;
	static const TCHAR* const BeamMaterial;
	static const TCHAR* const PoolDecal;

	/** Every file above. A floor that shows one asks for them when it is built, so none comes late. */
	static TArray<FString> Files();

	/** Among decals: the pale stone under a light, over ground that hurts and under whatever opens in the floor. */
	static const int32 LitStoneOrder;
	/** Among decals: a hole or a slab that opens in the floor, over the stone and under every warning, which are at 0. */
	static const int32 OpenedOrder;

	/** How thick a decal's box is, half of it: the floor is flat where these lie. */
	static constexpr float HalfThicknessCm = 10.0f;

	/**
	 * A picture let into the floor under `On`, round, `RadiusCm` to its true edge and drawn `PastCm` beyond it, or null
	 * while its file is not there. `Turn`: which way it lies, in degrees, so that two of a kind do not lie alike.
	 * `OutPaint` is what its numbers are set on.
	 */
	static UDecalComponent* Lay(AActor& On, const TCHAR* Path, float RadiusCm, float PastCm, int32 SortOrder, double Turn,
								const FLinearColor& Light, UMaterialInstanceDynamic*& OutPaint);

	/**
	 * WHEN A PICTURE'S FILE IS MISSING: a flat black disc with a rim of `Rim`, in the red warnings' own material, so that
	 * what takes or holds the player is never unmarked for want of a file. Null where that material is missing too.
	 */
	static UProceduralMeshComponent* LayFlat(AActor& On, float RadiusCm, const FLinearColor& Rim);
	static void ColourFlat(const UProceduralMeshComponent* Flat, const FLinearColor& Rim);
	static constexpr float FlatRimWidthCm = 35.0f;

	/** A place's own lot, 0 to 1, the same every time the floor is built. */
	static double LotOf(const FVector& Place);
};

/**
 * A CHASM OF `Void_Those_in_the_Dark`: A HOLE IN THE FLOOR. The owner, 2026-12-26: "The void dungeon modifier that places
 * chasms you can fall into, you can't see the chasms?" A torn edge that is never a circle, the broken floor sagging into
 * it, a shaft whose walls are seen under the edge as the camera moves, and dark violet far below. Its edge lies on the
 * ring that falls (`UCataclysmDungeonModifierEffects::ThoseInTheDarkMarkRadiusCm`) and nowhere outside it.
 *
 * ROUND IT, AS FAR AS IT PULLS, dust and thin violet threads run towards it over the floor, thicker the nearer, so that
 * a player sees where the pull begins before it has them.
 *
 * It only draws: the game mode asks who falls and who is pulled.
 */
UCLASS()
class CATACLYSM_API ACataclysmChasm : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmChasm();

	/** One at `Where` on the floor, or null with no world. */
	static ACataclysmChasm* Open(UWorld* World, const FVector& Where);

	/** Lays what does not lie yet. True once the hole and its field both lie. */
	bool Dress();
	bool IsDressed() const { return Hole != nullptr && Field != nullptr; }

	const UDecalComponent* GetHole() const { return Hole; }
	const UDecalComponent* GetField() const { return Field; }
	/** Whether it is marked flat for want of the hole's file. */
	bool IsMarkedFlat() const { return Flat != nullptr; }

	/** The broken floor round the hole is drawn this far past the ring that falls, and the field this far past the pull. */
	static constexpr float LipCm = 70.0f;
	static constexpr float PastThePullCm = 20.0f;

	/**
	 * How fast a chasm pulls somebody `CmFromTheMiddle` away, flat: `ThoseInTheDarkPullCmPerSecondAt`. THE CONSOLE VARIABLE
	 * `Cataclysm.ChasmPullCmPerSecond`, WHILE IT IS 0 OR MORE, IS THE SPEED WHERE THE PULL BEGINS, and the whole curve is
	 * scaled with it: 0 is no pull anywhere.
	 */
	static float PullCmPerSecondAt(float CmFromTheMiddle);

private:
	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<USceneComponent> Middle;

	UPROPERTY()
	TObjectPtr<UDecalComponent> Hole;

	UPROPERTY()
	TObjectPtr<UDecalComponent> Field;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Flat;
};

/**
 * THE FOG OF THE DARK FLOOR. The owner, 2026-12-26: "when it's "those in the dark" there's no atmosphere, it seems like
 * you can see the entire floor until enemies just start appearing out of nowhere. I'm thinking it should be like really
 * thick, deeeep purple fog."
 *
 * THREE SHEETS OVER THE FLOOR, one above the other, that drift in the world and never with the player. BEYOND WHAT THE
 * PLAYER SEES THERE (`ThoseInTheDarkSightCm`) they are as good as closed, so the floor is not seen and a creature comes
 * out of fog and not out of nothing. ROUND THE PLAYER THEY ARE OPEN, from `ClearShare` of that distance inward, measured
 * where the camera's line meets the floor, so that an enemy near the player is seen from its feet to its head; only a
 * thin veil lies there, low, and wisps that reach in from the fog's uneven edge on the lowest sheet. The fog rolls in billows,
 * the same on all three sheets but for a step aside: all of that is the material's (`tools/generate_void_dungeons.py`).
 *
 * IT NEVER HIDES A WARNING: it is drawn before every effect and every red warning (`FCataclysmEnemyVisuals`), as the
 * smoke of the lava islands is. GROUND THAT HURTS, WHICH IS THE FLOOR ITSELF, IS UNDER IT beyond the clear round, where
 * it can hurt nobody who is seen.
 *
 * It goes of itself when the player is on the dark floor no longer.
 */
UCLASS()
class CATACLYSM_API ACataclysmDarkFog : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmDarkFog();

	/** While `SightCm` is above 0: the fog is there, round `Player`, open as far as that. Raised when `Fog` holds none. */
	static void Keep(TWeakObjectPtr<ACataclysmDarkFog>& Fog, ACataclysmPlayerCharacter* Player, float SightCm);

	virtual void Tick(float DeltaSeconds) override;

	float GetSightCm() const { return SightCm; }
	bool IsDressed() const { return Paint != nullptr; }
	const UProceduralMeshComponent* GetSheets() const { return Sheets; }

	/** The sheets reach this far each way from the player, which is past everything the camera sees. */
	static constexpr float HalfSideCm = 7000.0f;
	static constexpr int32 SheetCount = 3;
	static constexpr float LowestSheetCm = 70.0f;
	static constexpr float BetweenSheetsCm = 95.0f;
	/** The share of the sight within which nothing but the low mist lies. */
	static constexpr float ClearShare = 0.6f;

private:
	bool Dress();

	UPROPERTY(VisibleAnywhere, Category = "Cataclysm|Dungeon")
	TObjectPtr<USceneComponent> Middle;

	UPROPERTY()
	TObjectPtr<UProceduralMeshComponent> Sheets;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;

	TWeakObjectPtr<ACataclysmPlayerCharacter> Round;

	/** Where it was raised: the material counts from here, a place in the world being too large a number for it. */
	FVector RaisedAt = FVector::ZeroVector;

	float SightCm = 0.0f;
};

/**
 * THE LIGHT THAT TAKES VOIDLINGS OFF. The owner, 2026-12-26: "The "light" you use to cleanse yourself of the voidling
 * debuffs are like impact spots on the ground with yellow in the cracks. I think we should make them actual beams of
 * searing light, so they're more obvious."
 *
 * A BEAM FROM ABOVE: a narrow white-hot core and round it a faint shaft that is as wide at the floor as the light
 * reaches, both fading upward, light running down them and motes rising; and on the floor a seared, pale pool whose edge
 * is where the light ends. What the light does is the game mode's and is not changed.
 *
 * IT STANDS ON THE GROUND THAT IS THE LIGHT and goes with it. Nothing of it hides an enemy: it adds light and covers
 * nothing, and red warnings are drawn over it.
 */
struct CATACLYSM_API FCataclysmCleansingLight
{
	/**
	 * The beam and the pool on `Ground`, `RadiusCm` wide. TRUE ONLY WHEN IT WAS RAISED BY THIS CALL: false where it stands
	 * already and while its files are not there, and then whoever asks leaves the ground drawn as it was.
	 */
	static bool Raise(AActor& Ground, float RadiusCm);

	static bool StandsOn(const AActor& Ground);

	/** What every part of it is tagged with. */
	static const FName Tag;

	static constexpr float CoreRadiusCm = 30.0f;
	static constexpr float CoreHeightCm = 2600.0f;
	/** The shaft's foot as a share of the light's radius, its top in cm, and its height. */
	static constexpr float ShaftFootShare = 0.9f;
	static constexpr float ShaftTopRadiusCm = 110.0f;
	static constexpr float ShaftHeightCm = 2200.0f;
	static constexpr float PoolPastCm = 20.0f;
};
