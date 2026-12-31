// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "CataclysmGroundLook.generated.h"

class ACataclysmGroundZone;
class UDecalComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMesh;

/** What every broken ground of one damage type is drawn with besides its own material. */
struct FCataclysmGroundLookParts
{
	/** The dust as it shuts, made for a radius of 5 m. */
	const TCHAR* Settle;
	/** The material of its stones. */
	const TCHAR* StonePaint;
	/** Broken stones from the smallest to the largest, their middle at nought. Each is drawn as large as it is asked for. */
	TConstArrayView<const TCHAR*> Flying;
	/** Pieces of the floor from the smallest to the largest: they lie, the floor's old top at nought, longer along X than wide. */
	TConstArrayView<const TCHAR*> Slabs;
	/** Tall ones that stand, from the highest to the lowest, wider along X than deep. 40 cm of each are below the floor. */
	TConstArrayView<const TCHAR*> Tall;
};

/** Where a slab of the floor leans at the edge of what broke, as a share of its radius along the picture's two sides, and which way it faces. */
struct FCataclysmSlabPlace
{
	float Across;
	float Down;
	float FacesDegrees;
};

/** Plates of the floor that jump up and drop back, ring after ring from the middle outward (`ACataclysmGroundLook::RunAWave`). */
struct FCataclysmPlateWave
{
	/** The outer edge of the last ring: as far as the blow strikes. */
	float RadiusCm = 0.0f;
	/** How high the middle of a plate rises. */
	float HighCm = 45.0f;
	/** How long a plate is, more or less. */
	float LongCm = 95.0f;
	/** When the last ring rises, after the first. */
	float RunsSeconds = 0.33f;
	/** How long nothing of it is seen yet: a second wave behind a first. */
	float LateSeconds = 0.0f;
};

/** One piece of a ring torn into the floor: where it begins and how far it goes round to the left, in degrees from `FCataclysmTornRing::FacingDegrees`. */
struct FCataclysmRingPiece
{
	float FromDegrees;
	float LongDegrees;
};

/** A ring torn into the floor in pieces (`ACataclysmGroundLook::TearARing`): what is not named stays whole. */
struct FCataclysmTornRing
{
	TConstArrayView<FCataclysmRingPiece> Pieces;
	float RadiusCm = 0.0f;
	/** As for `OpenALine`. */
	float HalfWidthCm = 30.0f;
	float FacingDegrees = 0.0f;
	/** How long the point that tears it takes to go once round. */
	float RunsSeconds = 0.0f;
	/** Whether slabs of the floor lean outward along it. */
	bool bSlabs = false;
	/** When it closes by itself. Nought: when it is told to. */
	float Seconds = 0.0f;
};

/** How a line is torn open, where it is not as `ACataclysmGroundLook::OpenALine` tears one by itself. */
struct FCataclysmTornLine
{
	/** How long the slabs along it are, of the usual 50 to 105 cm. Nought: none lean along it. */
	float SlabTimes = 1.0f;
	/** How long nothing of it is seen yet. */
	float LateSeconds = 0.0f;
	/** How fast it runs from its near end to its far one. Nought: as fast as every break, 41 m in a second. */
	float RunsCmASecond = 0.0f;
};

/** How a skill breaks the ground, as it is drawn. One row a skill, in `CataclysmGroundLooks<type>.cpp`. */
struct FCataclysmGroundLookRow
{
	/** The skill's row in the skill table. */
	const TCHAR* SkillRow;

	/** The material of the broken ground, or null for a ridge, which is stones alone and the cracks at its foot. */
	const TCHAR* Material;

	/** How deep it looks at its deepest. The floor itself stays flat. */
	float DepthCm;

	/** How many stones break loose, fewer where it is less than 2 m wide. Two in three fly outward. They lie where they fell until it closes. */
	int32 Stones;

	/** Above nought: no terrain draws it. It opens where the strike came down, this wide and for so long. */
	float WhereItStruckRadiusCm;
	float WhereItStruckSeconds;

	/** The effect its burning ground is drawn with in place of the usual flames, or null when it leaves none. See `OpenUnder`. */
	const TCHAR* GroundSystem = nullptr;

	/** Under a line: several side by side along it, and not one as large as the whole line. */
	bool bOneAfterAnother = false;

	/**
	 * Other pictures of the same break, or null. Each time one of them all is drawn at random. A break that has some is a crack, and a blow
	 * into one that is still open opens that one further instead of laying another over it. For a ridge: the cracks at its foot.
	 */
	const TCHAR* Others[2] = {nullptr, nullptr};

	/** Where slabs of the floor lean, in the picture its material shows: along the edges that are deep there. */
	TConstArrayView<FCataclysmSlabPlace> Slabs;

	/** Under a line in place of `Material`: a picture whose pieces join at both ends, with slabs that lean along it. Null for the same as elsewhere. */
	const TCHAR* AlongALine = nullptr;

	/** Its plates and pieces are thrown by themselves too (`RunAWave`, `ScatterPieces`, `HeapUp`), so their models are always read in. */
	bool bThrowsPieces = false;

	/** How long a slab that leans in it is, as a share of its radius. */
	float SlabShare = 0.22f;

	/** What a slab leans by, of the 15 to 50 degrees that one by a pit does. */
	float SlabLeans = 1.0f;

	/** Above nought: it opens under a servant that climbs out of it, this wide and across the way that one faces. */
	float UnderWhatRisesCm = 0.0f;

	/**
	 * Its skill's own looks open it where they say: under a machine, along a line. A blow of the skill that strikes an area opens none by itself
	 * (`UCataclysmSkillTemplate::DrawTheStrikeAt`), or a trap two metres wide would break a field four metres wide each time it went off.
	 */
	bool bOnlyWhereItsLooksSay = false;

	/**
	 * Above nought: `AlongALine` is a picture of a WHOLE WAY and no piece that joins the next (`M_War_TornGround`, `tools/war_ground_pictures.py`). It is
	 * laid in pieces about so long, each one of its picture's three bands, its sides changed over or not, and each breaks from its near end to its far
	 * one as fast as what tears it goes. A piece is stretched or pressed along the way only. Such a row is laid by `OpenALine` alone.
	 */
	float WholeWayCm = 0.0f;
	/** How deep such a way looks; `DepthCm` is what the skill breaks elsewhere. */
	float WayDepthCm = 0.0f;

	/**
	 * Above nought: the floor dents under whoever its blow LANDED ON, this wide and for so long, where that one stood when it was struck (the War
	 * Fist's Haymaker). A blow that lands on nobody opens nothing: `OpenUnderTheStruck`.
	 */
	float UnderTheStruckCm = 0.0f;
	float UnderTheStruckSeconds = 0.0f;

	/** Its damage type's, filled in as the types are joined. */
	const FCataclysmGroundLookParts* Parts = nullptr;
};

/**
 * WHICH OF THE THREE WAYS IN A PICTURE OF A WHOLE WAY IS LAID: -1, 0 or 1; its sides changed over or not; how long what tears it takes along it; and the
 * radius its picture was drawn for, which it keeps ACROSS the way however much shorter or longer the piece is: a furrow is as wide after two metres as after six.
 */
struct FCataclysmBandOfAWay
{
	int32 Band = 0;
	bool bMirrored = false;
	float RunsSeconds = 0.1f;
	float DrawnForCm = 0.0f;
};

/** Where something came through the floor, to which side it threw the stones it broke loose, how many, and how much later than now. */
struct FCataclysmThrownFrom
{
	FVector At = FVector::ZeroVector;
	FVector Toward = FVector::ForwardVector;
	int32 Count = 0;
	float LateSeconds = 0.0f;
};

/**
 * THE GROUND A SKILL HAS BROKEN: a pit, a bowl, a crack, or a ridge of rocks. Only the look. What stops, trips and holds is
 * `ACataclysmTerrain`, as before; it puts this on (`WearTheLookOf`) and closes it when it ends. The owner's rule of 2026-12-22: every
 * skill looks as it is meant to.
 *
 * THE FLOOR STAYS FLAT. A decal is drawn into it, whose material follows the line of sight down into a height picture
 * (`tools/generate_ground_looks.py`). A decal is drawn before everything see-through, so every enemy's warning lies above it.
 *
 * NOTHING HERE TICKS. The materials are told when it opened and when it began to close, and work out the rest from the time.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmGroundLook : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmGroundLook();

	/** How this skill's ground is drawn, or null when it has no look of its own. */
	static const FCataclysmGroundLookRow* RowFor(FName SkillRow);

	/** The files it is drawn with, for `FCataclysmReadyAssets`; none for a skill without one. */
	static TArray<FString> FilesOf(FName SkillRow);

	/** Break the ground open here. Null, and nothing drawn, when the skill has no look or its files are not here yet. */
	static ACataclysmGroundLook* Open(AActor& User, FName SkillRow, const FVector& OnTheFloor, float RadiusCm, FName DamageType,
									  TOptional<float> FacingDegrees = {});

	/** Break it open where a strike's blow came down, for a skill whose row says so; it closes by itself. */
	static ACataclysmGroundLook* OpenWhereItStruck(AActor& User, FName SkillRow, const FVector& From, const FVector& Toward,
												   FName DamageType);

	/** Under one that its blow landed on, where it stood, for a skill whose row says so; its picture's long side lies the way the blow went. It closes by itself. */
	static ACataclysmGroundLook* OpenUnderTheStruck(AActor& User, FName SkillRow, const FVector& WhereItStood, const FVector& TheBlowWent, FName DamageType);

	/** The same at a place, as wide as `RadiusCm`, for a strike that leaves no terrain there. It closes after so many seconds. */
	static constexpr float ForAWhileSeconds = 1.2f;
	static ACataclysmGroundLook* OpenForAWhile(AActor& User, FName SkillRow, FVector At, float RadiusCm, FName DamageType,
											   float Seconds = ForAWhileSeconds, TOptional<float> FacingDegrees = {});

	/** Under a servant as it climbs out, for a skill whose row says so. It is cold when that one stands, and closes by itself. */
	static constexpr float UnderWhatRisesSeconds = 0.4f;
	static ACataclysmGroundLook* OpenUnderWhatRises(AActor& User, FName SkillRow, const AActor& Rose, FName DamageType);

	/**
	 * Break the floor open under the burning ground a skill has just left, for a skill whose row says so: a pool as large as a round one,
	 * or a curve along a line, bent away from `From`. It closes when that ground ends, however it ends.
	 */
	static ACataclysmGroundLook* OpenUnder(AActor& User, FName SkillRow, ACataclysmGroundZone& Ground, const FVector& From,
										   FName DamageType);

	/** Raise rocks along these walls, each the unit cube scaled to a wall's size. */
	static ACataclysmGroundLook* Raise(AActor& User, FName SkillRow, const FVector& OnTheFloor, TConstArrayView<FTransform> Walls,
									   FName DamageType);

	/**
	 * A wave of floor plates from here outward, for a skill whose row throws pieces. EACH PLATE RISES, DROPS BACK AND SLIDES INTO THE FLOOR by its
	 * material's own words (`tools/war_heavy_moves.py`): nothing is left when this ends, and nobody closes it.
	 */
	static ACataclysmGroundLook* RunAWave(AActor& User, FName SkillRow, const FVector& At, const FCataclysmPlateWave& Wave, FName DamageType);

	/** Broken pieces thrown about as far as `RadiusCm`, which lie where they fell and sink after so many seconds. */
	static ACataclysmGroundLook* ScatterPieces(AActor& User, FName SkillRow, const FVector& At, float RadiusCm, int32 Count, float Seconds,
											   FName DamageType);

	/**
	 * Stone chips thrown up where a blow struck that opens no ground of its own, and low dust over the place at once: an
	 * enemy's blow, with the stones and the dust of `SkillRow`. Null where there is no floor, or its files are not here.
	 */
	static ACataclysmGroundLook* ThrowUpChips(AActor& User, FName SkillRow, const FVector& At, float RadiusCm, int32 Count, float Seconds,
											  FName DamageType);

	/**
	 * A FEW STONES BROKEN LOOSE AT EACH OF THESE PLACES AND THROWN TO ONE SIDE of it, each between so many cm long and most of them small: they have
	 * landed within half a second, lie where they fell for so long, and sink. The skill's own stones, as models: one look for all the places. Null
	 * where there is no floor under the first, or its files are not here.
	 */
	static ACataclysmGroundLook* ThrowAFew(AActor& User, FName SkillRow, TConstArrayView<FCataclysmThrownFrom> Places, float FromCm, float ToCm,
										   float LieSeconds, FName DamageType);

	/** ONE STONE broken loose, about as long as `LongCm`, which jumps so high after so many seconds and falls back into the floor. */
	static ACataclysmGroundLook* PryOut(AActor& User, FName SkillRow, const FVector& At, float LongCm, float HighCm, float LateSeconds, FName DamageType);

	/** Pieces in one heap that roll on each other until it is closed. */
	static ACataclysmGroundLook* HeapUp(AActor& User, FName SkillRow, const FVector& At, float RadiusCm, FName DamageType);

	/** The floor torn open along a line, wall to wall about a third of `HalfWidthCm` either side. Until it is closed, or for so many seconds. */
	static ACataclysmGroundLook* OpenALine(AActor& User, FName SkillRow, const FVector& From, const FVector& To, float HalfWidthCm, FName DamageType,
										   float Seconds = 0.0f, const FCataclysmTornLine& How = FCataclysmTornLine());

	/** A ring torn open round a place, in the pieces it names, by the picture of the row's lines. */
	static ACataclysmGroundLook* TearARing(AActor& User, FName SkillRow, const FVector& At, const FCataclysmTornRing& Ring, FName DamageType);

	/**
	 * Plates along both edges of a line, which snap up and away from it from the near end to the far one and drop back. `Wave.RadiusCm` is how far to
	 * each side it strikes. Nothing is left when this ends.
	 */
	static ACataclysmGroundLook* RunAWaveAlong(AActor& User, FName SkillRow, const FVector& From, const FVector& To, const FCataclysmPlateWave& Wave,
											   FName DamageType);

	/** How long a plate of a wave takes from the floor back into it. */
	static float PlateSeconds(float HighCm);

	/** The most of one user's looks that open in one frame where a blow cracks the floor under every enemy it struck, the nearest first. */
	static constexpr int32 MostForOneBlow = 12;

	/** Whether that many more cracks may open now: they do while no more than `MostForOneBlow` have, or where one is open already. */
	static bool HasRoomFor(const AActor& User, FName SkillRow, const FVector& OnTheFloor, float RadiusCm, int32 HowMany);

	/** It goes along with burning ground that moves. */
	void MoveBy(const FVector& Delta);

	/** The glow goes out, the cracks narrow from the rim to the middle until they are shut, or the rocks sink one after another, and dust lies
	 *  over it: `ClosingSeconds` in all. Then it is gone. */
	void Close();

	/** A later blow into it: hot again, a little deeper, and as large as both reach. It then closes when the last of them ends. */
	void StrikeAgain(const FVector& OnTheFloor, float RadiusCm);

	/**
	 * How brightly it goes on glowing once the heat of the blow that opened it is gone, as a share of its brightest: for ground that grows hotter
	 * while it lies open. The veins stay as thin as they are; what changes is their heat, from a dull dark brown to pale.
	 */
	void GlowAs(float Share);
	/** The share it was last told to glow at; 1 for ground nobody told. */
	float GlowsAs() const { return GlowShare; }
	/** What the dimmest of that still shows of the material's `Stays`: dark red lines. At 0.1, until 2026-12-30, they were brown and hardly lines. */
	static constexpr float DimmestGlow = 0.2f;

	/** How many blows hold it open. */
	int32 HeldOpenBy() const { return Holds; }

	bool IsClosing() const { return bClosing; }
	const UDecalComponent* Broken() const { return Decal; }
	int32 StoneCount() const;
	/** In how many places dust rises as it shuts. */
	int32 DustPlaces() const { return Settles.Num(); }

	/** Shut after 1.3 seconds; a stain of soot stays two seconds longer. */
	static constexpr float ClosingSeconds = 3.5f;
	/** Half the decal's width for a radius of 1: the pictures leave a border round the broken ground (`tools/ground_pictures.py`). */
	static constexpr float PictureReach = 1.25f;
	/** The box is this thin either way, so that it lies on the floor and hardly touches the feet that stand on it. */
	static constexpr float HalfThicknessCm = 4.0f;
	/** One band of a picture of a whole way, as a share of the picture: `BAND_STEP` in `tools/generate_war_spear.py`. Its decal is as narrow. */
	static constexpr float BandShare = 328.0f / 1024.0f;
	/** How many stones it holds, thrown and leaning. Read by tests. */
	int32 StonesShown() const;

private:
	static ACataclysmGroundLook* OpenUntilShut(AActor& User, FName SkillRow, FVector At, float RadiusCm, float Seconds, FName DamageType,
												TOptional<float> FacingDegrees = {});
	static ACataclysmGroundLook* Make(AActor& User, FName SkillRow, const FVector& OnTheFloor);
	/** The one of this user's that is open here, for a look that a later blow opens further, or null. */
	static ACataclysmGroundLook* OpenAt(const AActor& User, const FCataclysmGroundLookRow& Row, const FVector& OnTheFloor, float RadiusCm);
	/** Whether there is floor here, as high as in the middle. Always, where none is under the middle either. */
	bool IsFloorAt(const FVector& Where) const;
	/** Its own copy of a material, told when it opened and in which colour it burns. */
	UMaterialInstanceDynamic* Its(const TCHAR* Path, FName DamageType);
	/** A picture of broken ground laid into the floor here, one of the row's at random. Null when its material is not here. */
	UDecalComponent* LayAPicture(const FVector& At, float RadiusCm, float DepthCm, float TurnDegrees, FName DamageType, float LateSeconds,
								 const TCHAR* Only = nullptr, const FCataclysmBandOfAWay* Band = nullptr);
	/** One that is stones alone, at the floor under a place. Null when its files are not here, or there is no floor. */
	static ACataclysmGroundLook* MakeOfPieces(AActor& User, FName SkillRow, FVector At);
	/** Its stones are told now when they sink, and it goes by itself. */
	void SinkAfter(float Seconds);
	/** Low dust and crumbs here, as wide as `RadiusCm`. Nothing when its dust is not here. */
	void RaiseDust(const FVector& At, float RadiusCm) const;
	/** It lasts as long as this burning ground does. */
	void LastAsLongAs(ACataclysmGroundZone& Ground);
	/** The mesh of a stone and how far it reaches at its longest, or null when it is not here. */
	static UStaticMesh* Stone(const TCHAR* Path, FVector& OutSizeCm);
	/** One stone: where it stands, how late it comes, and how far it rises or how fast it was thrown. */
	void AddStone(UStaticMesh* Shape, const FTransform& Where, float LateSeconds, float RisesCm, const FVector& ThrownAt, FRandomStream& Lot);
	void PaintTheStones(FName DamageType);
	void ThrowStones(int32 Count, float RadiusCm);
	/** A slab lifted at the edge that looks back along `Out`, about as long as `LongCm`, its far edge in the floor. */
	void LeanASlab(const FVector& At, const FVector& Out, float LongCm, float LiftDegrees, float LateSeconds, FRandomStream& Lot);

	/** The row it was made from, which lives as long as the program. */
	const FCataclysmGroundLookRow* Look = nullptr;

	UPROPERTY()
	TObjectPtr<UDecalComponent> Decal;

	/** One for each shape of stone, made when the first of that shape is needed. */
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Stones;

	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Paints;

	/** See `GlowAs`. */
	float GlowShare = 1.0f;

	/** Where dust rises as it shuts, and how wide. */
	struct FSettles
	{
		FVector At;
		float RadiusCm;
	};
	TArray<FSettles> Settles;

	/** Whose skill broke it: another's blow opens its own. */
	TWeakObjectPtr<AActor> BrokenBy;
	/** When, by the world's clock, which stands still within one frame. */
	double BrokenAt = 0.0;
	/** The height of the floor under its middle, or nothing where there is none. */
	TOptional<float> FloorCm;
	int32 Holds = 1;

	bool bClosing = false;
};
