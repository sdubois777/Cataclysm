// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "AbilitySystem/CataclysmModelLook.h"

/** THOSE OF WAR'S TWELVE SIGNS THAT ARE MODELS (`docs/Skill_Looks.md`, "Twelve signs, each with one meaning"; approved by the owner on 2026-12-23).
 *  Dust, sparks, the stripe of chalk and the knee need no model and are not here. */
enum class ECataclysmWarSign : uint8
{
	/** Pieces of its armor hang loose: its armor is reduced. One to eight steps, one plate each. */
	Plates,
	/** Clay on the legs: it is slowed. To the ankles, the knees or the hips, one to three steps. */
	Earth,
	/** Iron through a foot into the floor: it is pinned. */
	Bolt,
	Stake,
	Spike,
	/** Torn ends of a lash on both arms: it deals less damage. */
	LeatherEnds,
	/** Blue-grey cloth on the right arm, only on the player's side: stronger, faster or better protected for a while. */
	BannerCloth,
	/** An open cut in the chest: it bleeds. One to three steps, by how strong the bleed is. The drops that fall are not a model.
	 *  AND TWO MORE FOR THE GREATAXE: `LevelCut`, straight across at one height, and `CrossedCuts`. */
	OpenCut,
	// AND TWO THINGS THAT ARE NO SIGN but hang on a body in the same way.
	/** Combat Stance's small round shield on the free left fist, or strapped to the outside of that forearm when the hand holds a second weapon. WITH A
	 *  SHIELD IN THAT HAND there is no second one: its cloth hangs on the real one. */
	RoundShield,
	/** Skirmish's short sword, stuck slanting through the thigh that is nearer to where it came from. */
	StuckSword,
	/** AND CLEAVING BLOW'S ONE PLATE, torn half off: the first of `Plates`, twice as large, where that one hangs. */
	OnePlate,
	Count
};

/** One sign on one body. */
struct FCataclysmWarSignAsk
{
	ECataclysmWarSign Sign = ECataclysmWarSign::Plates;

	/** How strong it is, from 1 on; what a step means stands at each sign. More than a sign has is as many as it has. */
	int32 Steps = 1;
	/** SO MANY OF THEM ARE ON THE BODY ALREADY, from an earlier call: only what is new comes. A cut and an iron come whole each time. */
	int32 Had = 0;

	/** From its first moment to its last. NOUGHT STAYS UNTIL `Close`. */
	float Seconds = 0.0f;
	float LateSeconds = 0.0f;
	/** From 0 to 1: how much of it is dissolved in fine dots. */
	float SeeThrough = 0.0f;

	/** What sways differently on each body; drawn by lot when unset. */
	TOptional<float> Own;

	/** Where the blow came from: iron leans to there, and a cut is on that side of the chest. Unset it is the body's front. */
	TOptional<FVector> From;
};

/**
 * WHERE WAR'S SIGNS SIT ON A BODY AND HOW LARGE THEY ARE THERE. What a look can do while it lives and how it ends is `ACataclysmModelLook`'s. The
 * models are made by `tools/models/war_signs.py`, their materials by `tools/generate_war_signs.py`; what the three numbers of shape mean for each
 * stands in `tools/war_sign_moves.py`, and they are not lengths in centimetres, so `GrowTo` is not for them.
 *
 * A SIGN IS PUT ON BY WAR'S OWN SKILLS ONLY, with their class nodes and enchantments (the coordinator's ruling, 2026-12-23).
 *
 * ONE SIGN CAN BE SEVERAL LOOKS, one for each limb, because each goes with its own bone.
 */
struct CATACLYSM_API FCataclysmWarSigns
{
	/** The steps of `OpenCut` that say how it runs. */
	static constexpr int32 LevelCut = 4;
	static constexpr int32 CrossedCuts = 5;

	struct FPlaced
	{
		FCataclysmModelPiece Piece;
		FCataclysmModelHold Holds;
	};

	/** THE ONE FUNCTION THAT PUTS A SIGN ON. Empty, and nothing drawn, while the files are not here. */
	static TArray<ACataclysmModelLook*> Show(const AActor& User, const AActor& On, const FCataclysmWarSignAsk& Ask);

	/** What `Show` puts where, without drawing it. */
	static TArray<FPlaced> PlacesOn(const AActor& On, const FCataclysmWarSignAsk& Ask);

	/** A place on the rim of the shield Combat Stance is held with, the small one or the real one, and the way out from its middle. */
	struct FRim
	{
		USceneComponent* On = nullptr;
		FName Bone;
		FVector At = FVector::ZeroVector;
		FVector Out = FVector::ForwardVector;
	};
	/** @param Round  how far round it, from 0 to 1. */
	static FRim RimOfTheStance(const AActor& Bearer, float Round);

	/** Every file a sign may need, for `FCataclysmReadyAssets`. */
	static TArray<FString> FilesOf(TConstArrayView<ECataclysmWarSign> Signs);

	/**
	 * Where a model made for a body sits on this one, for what War's skills wear or throw round an enemy: round the chest (its zero 46 cm under shoulders
	 * 38 cm apart, facing +x), along a forearm from the elbow on (+x to the hand, 22 cm long), or on the floor between two feet that stand along y.
	 */
	enum class EPart : uint8 { Chest, LeftForearm, RightForearm, Feet };
	struct FPlace
	{
		FTransform Stands;
		USceneComponent* On = nullptr;
		FName Bone;
		/** Over the floor under it, as a material counts it: before the model was made larger or smaller. */
		float HighCm = 0.0f;
	};
	static FPlace PlaceOf(const AActor& On, EPart Part);
};
