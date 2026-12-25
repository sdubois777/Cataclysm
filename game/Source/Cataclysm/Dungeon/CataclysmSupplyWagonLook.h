// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Components/SceneComponent.h"
#include "CataclysmSupplyWagonLook.generated.h"

class UAnimSequence;
class USkeletalMeshComponent;
class UStaticMeshComponent;

/** What a supply wagon looks like: what it has lost, never what it is doing. */
enum class ECataclysmWagonCondition : uint8
{
	Whole,
	/** Below half its health: it leans on a broken wheel and its canvas is torn. */
	Damaged,
	/** Destroyed: a heap that lies there until the floor is left. */
	Broken
};

/** One file of the wagon's model. Lengths are centimetres from the wagon's middle on the floor, its front along +X. */
struct FCataclysmWagonPart
{
	/** The end of its file's name, `SM_War_SupplyWagon_<Name>`. */
	const TCHAR* Name;

	/** One bit for each condition it is seen in. */
	uint8 SeenIn;

	FVector Whole;
	FVector Damaged;

	/** How large a wheel is that turns as the wagon rolls, or nought. */
	float WheelRadiusCm;

	/** Which soldier pulls it, if it is a rope: it runs from its place to his shoulder. */
	int32 PulledBy = INDEX_NONE;
};

/**
 * WHAT IS SEEN OF SUPPLY LINES' WAGON: our own model with turning wheels, and the two soldiers who pull it on ropes. The
 * owner approved both on 2026-12-23. ONLY A PICTURE: nothing here collides, has health or can be a target, and it knows no
 * rule. `ACataclysmSupplyWagon` tells it what to show.
 *
 * WITHOUT THE MODEL'S FILES it is a plain box, and without the soldiers' pack it rolls alone, with no ropes.
 */
UCLASS()
class CATACLYSM_API UCataclysmSupplyWagonLook : public USceneComponent
{
	GENERATED_BODY()

public:
	UCataclysmSupplyWagonLook();

	static constexpr int32 Soldiers = 2;

	/** Whether a bone or a material of the soldiers' body, by its name, belongs to the sword or the shield. Neither is drawn. */
	static bool IsHeld(const FString& Name);

	/** How long a rope's file is, along +X from its knot. It is stretched to the shoulder. */
	static constexpr float RopeLongCm = 120.0f;

	/** It looks damaged below this share of its health, as every placed thing does. */
	static constexpr float DamagedBelow = 0.5f;

	/** Every file of the model. */
	static TConstArrayView<FCataclysmWagonPart> AllParts();
	static FString PathOf(const FCataclysmWagonPart& Part);

	/** Where a part stands, and how far a wheel has turned once the wagon has rolled `RolledCm`. */
	static FTransform PlaceOf(const FCataclysmWagonPart& Part, ECataclysmWagonCondition Condition, float RolledCm);

	/** Where a soldier stands: in the loop at the end of a rope. */
	static FVector PlaceOfSoldier(int32 Which);

	/** Where the rope of this soldier ends, in the world: his outer shoulder. Without him the rope is not drawn. */
	FVector ShoulderOf(int32 Which) const;

	/** Draws the ropes to where the shoulders are in this frame. */
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

	/** Loads what is there and shows it whole. */
	void Begin();

	void SetCondition(ECataclysmWagonCondition Now);

	/** Turns the wheels to `RolledCm` of the way. */
	void SetRolled(float RolledCm);

	/** The soldiers walk, or stand. */
	void SetRolling(bool bNow);

	ECataclysmWagonCondition ConditionNow() const { return Condition; }

	/** Whether the model's files are here and it is drawn instead of the box. */
	bool HasItsModel() const { return !Parts.IsEmpty(); }

	/** For tests: the box, a part's mesh by its number in `AllParts` or null, and a soldier or null. */
	const UStaticMeshComponent* StandInBox() const { return StandIn; }
	const UStaticMeshComponent* PartMesh(int32 Which) const { return Parts.IsValidIndex(Which) ? Parts[Which] : nullptr; }
	const USkeletalMeshComponent* Soldier(int32 Which) const
	{
		return Pullers.IsValidIndex(Which) ? Pullers[Which] : nullptr;
	}

private:
	void Draw();
	void DrawTheRopes();
	void PlaySoldiersClip();

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> StandIn;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	UPROPERTY(Transient)
	TArray<TObjectPtr<USkeletalMeshComponent>> Pullers;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> WalkClip;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> StandClip;

	UPROPERTY(Transient)
	TObjectPtr<UAnimSequence> FallClip;

	ECataclysmWagonCondition Condition = ECataclysmWagonCondition::Whole;
	float Rolled = 0.0f;
	bool bRolling = false;
};
