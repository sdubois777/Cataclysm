// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmSkillVisuals.h"
#include "GameFramework/Actor.h"
#include "CataclysmSkillModel.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** What an `ACataclysmSkillModel` is made of. */
enum class ECataclysmSkillModel : uint8
{
	/** The user's own weapon a second time, in the enemy it holds there. Fire runs down its shaft from where it went in. */
	WeaponInTheEnemy,
	/** Up to forty of the user's weapons, point up out of the ground, the nearest first: over a circle, or along a line. */
	WoodOfWeapons,
	/** The same weapon once, slanting out of the floor where a shot came to rest, and hot for as long as the ground there burns. */
	WeaponInTheGround,
	/** Thick plates of dark stone round the user's legs, their edges glowing as thin cracks, from the feet up, as many as the strength says. */
	StoneOnTheLegs,
};

/**
 * THE LOOKS OF A SKILL THAT ARE MODELS AND NO PARTICLES (`FCataclysmOtherLook`): the spears of Impale, Nail Down and the Thicket, and the stone
 * of Unbroken. Made for the Demonic Greatsword and Spear on 2026-12-23. A skill of any weapon and damage type may have a row, in the .cpp.
 *
 * ONLY A LOOK. It blocks nothing and strikes nothing. It ends with what keeps it: the pin, the terrain, the buff.
 */
UCLASS(NotBlueprintable)
class CATACLYSM_API ACataclysmSkillModel : public AActor
{
	GENERATED_BODY()

public:
	ACataclysmSkillModel();

	/** The kind, as `FCataclysmOtherLook::All` lists it. */
	static const FCataclysmOtherLook Look;

	/** What a skill shows at a moment, or nothing. */
	static TOptional<ECataclysmSkillModel> KindFor(FName SkillRow, ECataclysmVisualMoment Moment);

	/** The most weapons in a wood, and the plates on a pair of legs. */
	static constexpr int32 MostInAWood = 40;
	static constexpr int32 MostPlates = 32;

	/** Where the weapons of a wood stand, flat and from its middle: over a circle this wide, none nearer than a body needs. */
	static TArray<FVector2D> PlacesInACircle(float RadiusCm);

	/** How many plates of stone are on the legs at a strength from 0 to 1. The whole of it at 1, and one as soon as there is any. */
	static int32 PlatesAt(float Strength);
	/**
	 * Eight plates make one ring, four on each leg: ankles, shins, knees, thighs. How many are left once the topmost ring has burst off, and never
	 * fewer than one.
	 */
	static constexpr int32 PlatesInARing = 8;
	static int32 LeftWithoutTheTopmostRing(int32 Worn);
	/** Of each plate, in the order they grow, right leg and left in turn: how long it is along the leg and how wide, in cm, and the side it faces in degrees from the front. */
	static TArray<FVector> PlateMeasures();
	/** How thick a plate of this width is, in cm: a shell on the leg, and a piece with sides once it flies. */
	static float PlateThickCm(float WideCm);
	/** How much of its glow the edge of a plate still has this long after it broke off: all of it at once, none after 0.4 seconds. */
	static float EdgeGlowAfter(float FlownSeconds);

	int32 WeaponsStanding() const;
	int32 PlatesOn() const { return PlatesWorn; }

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	static AActor* Begin(const AActor& User, FName SkillRow, ECataclysmVisualMoment Moment, FName DamageType, const FCataclysmVisualPlace& Place,
						 USceneComponent* On);
	static bool EndIt(AActor& Shown);
	static void Strengthen(AActor& Shown, float Strength);

	bool PutInTheEnemy(FName SkillRow, FName DamageType, const FCataclysmVisualPlace& Place, AActor* Enemy, const AActor& User);
	bool StandInTheGround(FName SkillRow, FName DamageType, const FCataclysmVisualPlace& Place, const AActor& User);
	bool RaiseAWood(FName SkillRow, FName DamageType, const FCataclysmVisualPlace& Place);
	bool GrowOnTheLegs(FName DamageType, const AActor& User);
	/** Where a plate that falls comes to rest: at this user's feet. */
	void FindTheFloor(const AActor& User);
	void WearPlates(int32 Count, bool bShatters = false);
	void BreakOff(int32 Index, bool bShatters);

	ECataclysmSkillModel Kind = ECataclysmSkillModel::WeaponInTheEnemy;
	bool bEnding = false;

	/** The weapon in the enemy. It is a part of that enemy, so it is gone when the enemy is. */
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> Weapon;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> Wood;

	/** The paint of the wood, one for all of it. */
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> Paint;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Plates;

	/** One for each plate: how far it has grown, from 0 to 1, and how it flies once it has broken off. */
	struct FPlate
	{
		float Full = 0.0f;
		FVector Scale = FVector::OneVector;
		FVector Speed = FVector::ZeroVector;
		float FlownSeconds = -1.0f;
	};
	TArray<FPlate> PlateStates;
	/** Each plate's own paint: dark stone whose edge glows, which goes dark on one that has broken off while the others keep it. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> PlatePaints;
	/** Where each sits on its bone, to put it back after it has fallen. */
	TArray<FTransform> PlateSits;
	TWeakObjectPtr<USkeletalMeshComponent> Legs;
	int32 PlatesWorn = 0;
	/** How strong it was told to be last, and the most plates it may wear until its user stands again: fewer from the first step on. */
	float ToldStrength = 0.0f;
	int32 AtMostWhileWalking = MostPlates;
	/** How bright the cracks blaze beyond their own glow, from 1 at that first step down to 0. */
	float Blaze = 0.0f;
	float FloorZ = 0.0f;
};
