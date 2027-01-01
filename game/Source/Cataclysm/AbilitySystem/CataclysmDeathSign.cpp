// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmDeathSign.h"

#include "AbilitySystem/CataclysmBodyLayers.h"
#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmSkillBodies.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "AnimationRuntime.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

const FName FCataclysmDeathSigns::OnTheBody(TEXT("DeathOnTheBody"));
const TCHAR* const FCataclysmDeathSigns::BodyMaterial = TEXT("/Game/Effects/Materials/M_Death_Body.M_Death_Body");
const TCHAR* const FCataclysmDeathSigns::SoulMaterial = TEXT("/Game/Effects/Materials/M_Death_Soul.M_Death_Soul");
const TCHAR* const FCataclysmDeathSigns::EdgeMaterial = TEXT("/Game/Effects/Materials/M_Death_Edge.M_Death_Edge");
const TCHAR* const FCataclysmDeathSigns::DullMaterial = TEXT("/Game/Effects/Materials/M_Death_Dull.M_Death_Dull");
const TCHAR* const FCataclysmDeathSigns::FlownMaterial = TEXT("/Game/Effects/Materials/M_Death_Flown.M_Death_Flown");
const TCHAR* const FCataclysmDeathSigns::PoleMaterial = TEXT("/Game/Effects/Materials/M_Death_Pole.M_Death_Pole");
const TCHAR* const FCataclysmDeathSigns::PallMaterial = TEXT("/Game/Effects/Materials/M_Death_Pall.M_Death_Pall");
const TCHAR* const FCataclysmDeathSigns::CopyMaterial = TEXT("/Game/Effects/Materials/M_Death_Copy.M_Death_Copy");
const FName FCataclysmDeathSigns::WoundRound(TEXT("DeathWoundRound"));
const TCHAR* const FCataclysmDeathSigns::ShroudMaterial = TEXT("/Game/Effects/Materials/M_Death_Shroud.M_Death_Shroud");
const FName FCataclysmDeathSigns::OnTheEdge(TEXT("DeathOnTheEdge"));
const FName FCataclysmDeathSigns::Dulled(TEXT("DeathDulled"));

namespace CataclysmDeathSignFile
{
	struct FFiles
	{
		const TCHAR* Model;
		const TCHAR* Material;
	};

	/** In the order of `ECataclysmDeathSign`. */
	constexpr FFiles Files[] = {
		{TEXT("/Game/Effects/Meshes/SM_Death_Bones.SM_Death_Bones"), TEXT("/Game/Effects/Materials/M_Death_Bones.M_Death_Bones")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Cloth.SM_Death_Cloth"), TEXT("/Game/Effects/Materials/M_Death_Cloth.M_Death_Cloth")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Knife.SM_Death_Knife"), TEXT("/Game/Effects/Materials/M_Death_Knife.M_Death_Knife")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Hour.SM_Death_Hour"), TEXT("/Game/Effects/Materials/M_Death_Hour.M_Death_Hour")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Arm.SM_Death_Arm"), TEXT("/Game/Effects/Materials/M_Death_Arm.M_Death_Arm")},
		{TEXT("/Game/Effects/Meshes/SM_Death_String.SM_Death_String"), TEXT("/Game/Effects/Materials/M_Death_String.M_Death_String")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Grass.SM_Death_Grass"), TEXT("/Game/Effects/Materials/M_Death_Grass.M_Death_Grass")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Chain.SM_Death_Chain"), TEXT("/Game/Effects/Materials/M_Death_Chain.M_Death_Chain")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Coffin.SM_Death_Coffin"), TEXT("/Game/Effects/Materials/M_Death_Coffin.M_Death_Coffin")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Bell.SM_Death_Bell"), TEXT("/Game/Effects/Materials/M_Death_Bell.M_Death_Bell")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Earth.SM_Death_Earth"), TEXT("/Game/Effects/Materials/M_Death_Earth.M_Death_Earth")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Banner.SM_Death_Banner"), TEXT("/Game/Effects/Materials/M_Death_Banner.M_Death_Banner")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Soul_Flies.SM_Death_Soul_Flies"), TEXT("/Game/Effects/Materials/M_Death_Soul_Flies.M_Death_Soul_Flies")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Toll.SM_Death_Toll"), TEXT("/Game/Effects/Materials/M_Death_Toll.M_Death_Toll")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Stone.SM_Death_Stone"), TEXT("/Game/Effects/Materials/M_Death_Stone.M_Death_Stone")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Slab.SM_Death_Slab"), TEXT("/Game/Effects/Materials/M_Death_Slab.M_Death_Slab")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Slab_Broken.SM_Death_Slab_Broken"), TEXT("/Game/Effects/Materials/M_Death_Slab_Broken.M_Death_Slab_Broken")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Ridge.SM_Death_Ridge"), TEXT("/Game/Effects/Materials/M_Death_Ridge.M_Death_Ridge")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Shade.SM_Death_Shade"), TEXT("/Game/Effects/Materials/M_Death_Shade.M_Death_Shade")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Dead_Arm.SM_Death_Dead_Arm"), TEXT("/Game/Effects/Materials/M_Death_Dead_Arm.M_Death_Dead_Arm")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Dead_Hand.SM_Death_Dead_Hand"), TEXT("/Game/Effects/Materials/M_Death_Dead_Hand.M_Death_Dead_Hand")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Wraith.SM_Death_Wraith"), TEXT("/Game/Effects/Materials/M_Death_Wraith.M_Death_Wraith")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Icicles.SM_Death_Icicles"), TEXT("/Game/Effects/Materials/M_Death_Icicles.M_Death_Icicles")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Skull.SM_Death_Skull"), TEXT("/Game/Effects/Materials/M_Death_Skull.M_Death_Skull")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Stalks.SM_Death_Stalks"), TEXT("/Game/Effects/Materials/M_Death_Stalks.M_Death_Stalks")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Print.SM_Death_Print"), TEXT("/Game/Effects/Materials/M_Death_Print.M_Death_Print")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Vial.SM_Death_Vial"), TEXT("/Game/Effects/Materials/M_Death_Vial.M_Death_Vial")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Lash.SM_Death_Lash"), TEXT("/Game/Effects/Materials/M_Death_Lash.M_Death_Lash")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Grasp.SM_Death_Grasp"), TEXT("/Game/Effects/Materials/M_Death_Grasp.M_Death_Grasp")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Collar.SM_Death_Collar"), TEXT("/Game/Effects/Materials/M_Death_Collar.M_Death_Collar")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Tow.SM_Death_Tow"), TEXT("/Game/Effects/Materials/M_Death_Tow.M_Death_Tow")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Noose.SM_Death_Noose"), TEXT("/Game/Effects/Materials/M_Death_Noose.M_Death_Noose")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Great_Hook.SM_Death_Great_Hook"), TEXT("/Game/Effects/Materials/M_Death_Great_Hook.M_Death_Great_Hook")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Splinter.SM_Death_Splinter"), TEXT("/Game/Effects/Materials/M_Death_Splinter.M_Death_Splinter")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Wing.SM_Death_Wing"), TEXT("/Game/Effects/Materials/M_Death_Wing.M_Death_Wing")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Rag.SM_Death_Rag"), TEXT("/Game/Effects/Materials/M_Death_Rag.M_Death_Rag")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Spill.SM_Death_Spill"), TEXT("/Game/Effects/Materials/M_Death_Spill.M_Death_Spill")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Reach.SM_Death_Reach"), TEXT("/Game/Effects/Materials/M_Death_Reach.M_Death_Reach")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Reaper.SM_Death_Reaper"), TEXT("/Game/Effects/Materials/M_Death_Reaper.M_Death_Reaper")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Nail.SM_Death_Nail"), TEXT("/Game/Effects/Materials/M_Death_Nail.M_Death_Nail")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Candle.SM_Death_Candle"), TEXT("/Game/Effects/Materials/M_Death_Candle.M_Death_Candle")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Frost.SM_Death_Frost"), TEXT("/Game/Effects/Materials/M_Death_Frost.M_Death_Frost")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Steed.SM_Death_Steed"), TEXT("/Game/Effects/Materials/M_Death_Steed.M_Death_Steed")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Crow.SM_Death_Crow"), TEXT("/Game/Effects/Materials/M_Death_Crow.M_Death_Crow")},
		{TEXT("/Game/Effects/Meshes/SM_Death_Shard.SM_Death_Shard"), TEXT("/Game/Effects/Materials/M_Death_Shard.M_Death_Shard")},
	};
	static_assert(UE_ARRAY_COUNT(Files) == static_cast<int32>(ECataclysmDeathSign::Count));

	/** The other models of a sign, drawn with that sign's material. */
	struct FOther
	{
		ECataclysmDeathSign Sign;
		const TCHAR* Model;
	};
	constexpr FOther Others[] = {
		{ECataclysmDeathSign::Grass, TEXT("/Game/Effects/Meshes/SM_Death_Grass_2.SM_Death_Grass_2")},
		{ECataclysmDeathSign::Grass, TEXT("/Game/Effects/Meshes/SM_Death_Grass_3.SM_Death_Grass_3")},
		{ECataclysmDeathSign::Coffin, TEXT("/Game/Effects/Meshes/SM_Death_Coffin_Open.SM_Death_Coffin_Open")},
		{ECataclysmDeathSign::Coffin, TEXT("/Game/Effects/Meshes/SM_Death_Coffin_End.SM_Death_Coffin_End")},
		{ECataclysmDeathSign::Coffin, TEXT("/Game/Effects/Meshes/SM_Death_Coffin_Lid.SM_Death_Coffin_Lid")},
		{ECataclysmDeathSign::Coffin, TEXT("/Game/Effects/Meshes/SM_Death_Coffin_Lid_2.SM_Death_Coffin_Lid_2")},
		{ECataclysmDeathSign::Chain, TEXT("/Game/Effects/Meshes/SM_Death_Rope.SM_Death_Rope")},
		{ECataclysmDeathSign::Chain, TEXT("/Game/Effects/Meshes/SM_Death_Hook.SM_Death_Hook")},
		{ECataclysmDeathSign::Stone, TEXT("/Game/Effects/Meshes/SM_Death_Stone_2.SM_Death_Stone_2")},
		{ECataclysmDeathSign::Stone, TEXT("/Game/Effects/Meshes/SM_Death_Stone_3.SM_Death_Stone_3")},
		{ECataclysmDeathSign::Ridge, TEXT("/Game/Effects/Meshes/SM_Death_Ridge_Skull.SM_Death_Ridge_Skull")},
		{ECataclysmDeathSign::Stalks, TEXT("/Game/Effects/Meshes/SM_Death_Stalks_Body.SM_Death_Stalks_Body")},
		{ECataclysmDeathSign::Lash, TEXT("/Game/Effects/Meshes/SM_Death_Lash_Hooks.SM_Death_Lash_Hooks")},
		{ECataclysmDeathSign::Tow, TEXT("/Game/Effects/Meshes/SM_Death_Tow_Rope.SM_Death_Tow_Rope")},
		{ECataclysmDeathSign::Splinter, TEXT("/Game/Effects/Meshes/SM_Death_Splinter_2.SM_Death_Splinter_2")},
		{ECataclysmDeathSign::Splinter, TEXT("/Game/Effects/Meshes/SM_Death_Splinter_3.SM_Death_Splinter_3")},
		{ECataclysmDeathSign::Splinter, TEXT("/Game/Effects/Meshes/SM_Death_Splinter_4.SM_Death_Splinter_4")},
		{ECataclysmDeathSign::Coffin, TEXT("/Game/Effects/Meshes/SM_Death_Rib.SM_Death_Rib")},
		{ECataclysmDeathSign::Nail, TEXT("/Game/Effects/Meshes/SM_Death_Nail_Board.SM_Death_Nail_Board")},
		{ECataclysmDeathSign::Nail, TEXT("/Game/Effects/Meshes/SM_Death_Nail_Board_2.SM_Death_Nail_Board_2")},
		{ECataclysmDeathSign::Nail, TEXT("/Game/Effects/Meshes/SM_Death_Nail_Bolt.SM_Death_Nail_Bolt")},
		{ECataclysmDeathSign::Candle, TEXT("/Game/Effects/Meshes/SM_Death_Candle_2.SM_Death_Candle_2")},
		{ECataclysmDeathSign::Candle, TEXT("/Game/Effects/Meshes/SM_Death_Candle_3.SM_Death_Candle_3")},
		{ECataclysmDeathSign::Shard, TEXT("/Game/Effects/Meshes/SM_Death_Shard_2.SM_Death_Shard_2")},
		{ECataclysmDeathSign::Shard, TEXT("/Game/Effects/Meshes/SM_Death_Shard_3.SM_Death_Shard_3")},
		{ECataclysmDeathSign::Shard, TEXT("/Game/Effects/Meshes/SM_Death_Shard_4.SM_Death_Shard_4")},
	};

	/** A time that never comes. */
	constexpr float Never = 1.0e9f;

	/** The body's numbers, by the names the material gives them. */
	const FName Bottom(TEXT("Bottom"));
	const FName Tall(TEXT("Tall"));
	const FName RimeWas(TEXT("RimeWas"));
	const FName RimeTo(TEXT("RimeTo"));
	const FName RimeFrom(TEXT("RimeFrom"));
	const FName RimeEnds(TEXT("RimeEnds"));
	const FName RotCm(TEXT("RotCm"));
	const FName RotFrom(TEXT("RotFrom"));
	const FName RotEnds(TEXT("RotEnds"));
	const FName Wound(TEXT("Wound"));
	const FName AshWas(TEXT("AshWas"));
	const FName AshTo(TEXT("AshTo"));
	const FName AshFrom(TEXT("AshFrom"));
	const FName AshEnds(TEXT("AshEnds"));

	float NowIn(const USkeletalMeshComponent& Body)
	{
		return Body.GetWorld() ? static_cast<float>(Body.GetWorld()->GetTimeSeconds()) : 0.0f;
	}

	/** The layer with all three on this body, told how tall the body is when it is new. Null when the material is not here yet. */
	FCataclysmLayerPaint LayerOn(USkeletalMeshComponent& Body)
	{
		UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::BodyMaterial);
		const USkeletalMesh* Model = Body.GetSkeletalMeshAsset();
		if (!Material || !Model)
		{
			return FCataclysmLayerPaint();
		}
		const bool bNew = !UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::OnTheBody);
		const FCataclysmLayerPaint Layer = UCataclysmBodyLayers::PutOn(Body, *Material, FCataclysmDeathSigns::OnTheBody);
		if (Layer && bNew)
		{
			// AS THE MODEL WAS MADE, before its bones move it: that is what the material measures on.
			const FBox Made = Model->GetImportedBounds().GetBox();
			Layer.SetScalarParameterValue(Bottom, static_cast<float>(Made.Min.Z));
			Layer.SetScalarParameterValue(Tall, static_cast<float>(Made.GetSize().Z));
		}
		return Layer;
	}

	/** Takes the layer off once none of the three is seen any more, and asks again then when one still is. READ FROM THE LAYER THAT LIES THERE NOW, because
	 *  the one an earlier question was about may be gone and another there; reading it also makes it count as put on last. */
	void TakeOffWhenAllAreGone(USkeletalMeshComponent& Body)
	{
		UWorld* World = Body.GetWorld();
		if (!World || !UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::OnTheBody))
		{
			return;
		}
		const FCataclysmLayerPaint Layer = LayerOn(Body);
		if (!Layer)
		{
			return;
		}
		const float RimeGone = Layer.K2_GetScalarParameterValue(RimeTo) > 0.0f
			? Layer.K2_GetScalarParameterValue(RimeEnds) + FCataclysmDeathSigns::RimeGoesSeconds
			: 0.0f;
		const float RotGone = Layer.K2_GetScalarParameterValue(RotCm) > 0.0f
			? Layer.K2_GetScalarParameterValue(RotEnds) + FCataclysmDeathSigns::RotGoesSeconds
			: 0.0f;
		const float AshGone = Layer.K2_GetScalarParameterValue(AshTo) > 0.0f
			? Layer.K2_GetScalarParameterValue(AshEnds) + FCataclysmDeathSigns::AshGoesSeconds
			: 0.0f;
		const float Gone = FMath::Max3(RimeGone, RotGone, AshGone);
		const float Left = Gone - NowIn(Body);
		if (Left <= 0.0f)
		{
			UCataclysmBodyLayers::TakeOff(Body, FCataclysmDeathSigns::OnTheBody);
			return;
		}
		// ONE THAT STAYS UNTIL IT IS ENDED is asked about again when it is.
		if (Gone < Never)
		{
			FTimerHandle Then;
			World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(&Body, [&Body] { TakeOffWhenAllAreGone(Body); }),
											  Left + 0.01f, /*bLoop=*/false);
		}
	}

	/** Lets one of the three end now, unless it is ending or was never there. */
	void EndNow(USkeletalMeshComponent& Body, FName Shown, FName Ends)
	{
		if (!UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::OnTheBody))
		{
			return;
		}
		const FCataclysmLayerPaint Layer = LayerOn(Body);
		const float Now = NowIn(Body);
		if (Layer && Layer.K2_GetScalarParameterValue(Shown) > 0.0f && Layer.K2_GetScalarParameterValue(Ends) > Now)
		{
			Layer.SetScalarParameterValue(Ends, Now);
			TakeOffWhenAllAreGone(Body);
		}
	}

	/** What the body holds in its two hands. */
	TArray<UStaticMeshComponent*> WeaponsOf(const ACharacter& Body)
	{
		TInlineComponentArray<UStaticMeshComponent*> All(&Body);
		TArray<UStaticMeshComponent*> Held;
		for (UStaticMeshComponent* One : All)
		{
			if (One->GetStaticMesh() && (One->GetFName() == FName(TEXT("RightHandWeapon")) || One->GetFName() == FName(TEXT("LeftHandWeapon"))))
			{
				Held.Add(One);
			}
		}
		return Held;
	}

	/** Takes the pale edge off once it is gone, and asks again when it was given more time since. */
	void TakeTheEdgeOffWhenGone(UStaticMeshComponent& Weapon, const FCataclysmLayerPaint& Paint)
	{
		UWorld* World = Weapon.GetWorld();
		if (!World)
		{
			return;
		}
		const float Left = Paint.K2_GetScalarParameterValue(ACataclysmModelLook::ClosesAt) + FCataclysmDeathSigns::EdgeGoesSeconds
			- static_cast<float>(World->GetTimeSeconds());
		if (Left <= 0.0f)
		{
			UCataclysmBodyLayers::TakeOff(Weapon, FCataclysmDeathSigns::OnTheEdge);
			return;
		}
		FTimerHandle Then;
		World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(&Weapon, [On = &Weapon, Its = Paint]
		{
			if (Its && UCataclysmBodyLayers::Has(*On, FCataclysmDeathSigns::OnTheEdge))
			{
				TakeTheEdgeOffWhenGone(*On, Its);
			}
		}), Left + 0.01f, /*bLoop=*/false);
	}

	/** A place in the world on the model as it was made: with the nearest bone, wherever that is now. */
	FVector OnTheModel(const USkeletalMeshComponent& Body, const FVector& At)
	{
		const FName Bone = Body.FindClosestBone(At);
		const int32 Index = Body.GetBoneIndex(Bone);
		if (Index == INDEX_NONE)
		{
			return Body.GetComponentTransform().InverseTransformPosition(At);
		}
		const FVector FromTheBone = Body.GetBoneTransform(Bone).InverseTransformPosition(At);
		return FAnimationRuntime::GetComponentSpaceTransformRefPose(Body.GetSkeletalMeshAsset()->GetRefSkeleton(), Index)
			.TransformPosition(FromTheBone);
	}
}

const TCHAR* FCataclysmDeathSigns::ModelOf(ECataclysmDeathSign Sign, int32 Which)
{
	if (Sign >= ECataclysmDeathSign::Count)
	{
		return nullptr;
	}
	TArray<const TCHAR*, TInlineAllocator<8>> All{CataclysmDeathSignFile::Files[static_cast<int32>(Sign)].Model};
	for (const CataclysmDeathSignFile::FOther& Other : CataclysmDeathSignFile::Others)
	{
		if (Other.Sign == Sign)
		{
			All.Add(Other.Model);
		}
	}
	return All[FMath::Abs(Which) % All.Num()];
}

const TCHAR* FCataclysmDeathSigns::MaterialOf(ECataclysmDeathSign Sign)
{
	return Sign < ECataclysmDeathSign::Count ? CataclysmDeathSignFile::Files[static_cast<int32>(Sign)].Material : nullptr;
}

TArray<FString> FCataclysmDeathSigns::FilesOf(TConstArrayView<ECataclysmDeathSign> Signs)
{
	TArray<FString> Files;
	for (const ECataclysmDeathSign Sign : Signs)
	{
		if (const TCHAR* Model = ModelOf(Sign))
		{
			Files.AddUnique(Model);
			Files.AddUnique(MaterialOf(Sign));
			for (const CataclysmDeathSignFile::FOther& Other : CataclysmDeathSignFile::Others)
			{
				if (Other.Sign == Sign)
				{
					Files.AddUnique(Other.Model);
				}
			}
		}
	}
	return Files;
}

ACataclysmModelLook* FCataclysmDeathSigns::Show(const AActor& User, TConstArrayView<FCataclysmDeathSignAsk> Asks,
												const FCataclysmModelHold& Holds)
{
	using namespace CataclysmDeathSignFile;
	TArray<FCataclysmModelPiece> Pieces;
	for (const FCataclysmDeathSignAsk& Ask : Asks)
	{
		if (!ModelOf(Ask.Sign))
		{
			continue;
		}
		FCataclysmModelPiece& Piece = Pieces.AddDefaulted_GetRef();
		Piece.Model = Files[static_cast<int32>(Ask.Sign)].Model;
		Piece.Material = Files[static_cast<int32>(Ask.Sign)].Material;
		Piece.LateSeconds = Ask.LateSeconds;
		Piece.Seconds = Ask.Seconds;
		Piece.SizeCm = Ask.SizeCm;
		Piece.SeeThrough = Ask.SeeThrough;
		const FVector Way = Ask.Toward - Ask.At;
		if (Ask.Sign == ECataclysmDeathSign::Bones)
		{
			// LEVEL ALONG THE FLOOR, wherever the two places stand over it.
			Piece.Stands = FTransform(Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), Ask.At);
			Piece.OverTheFloorCm = 0.0f;
			Piece.LengthCm = static_cast<float>(Way.Size2D());
			Piece.Bend = Ask.HighCm;
			// AS HIGH AS A BODY'S KNEE OR HIGHER they stand there as a body does.
			Piece.bCastsShadow = Ask.HighCm >= 50.0f;
		}
		else if (Ask.Sign == ECataclysmDeathSign::Cloth || Ask.Sign == ECataclysmDeathSign::Hour)
		{
			// ON THE FLOOR, whichever way that is from the place it was asked for.
			Piece.Stands = FTransform(Way.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), Ask.At);
			Piece.OverTheFloorCm = 0.0f;
			Piece.LengthCm = Ask.LengthCm;
			Piece.Bend = Ask.Sign == ECataclysmDeathSign::Hour ? Ask.TurnsSeconds : Ask.bRises ? 1.0f : 0.0f;
			Piece.bCastsShadow = Ask.Sign == ECataclysmDeathSign::Cloth;
		}
		else
		{
			// ALONG THE ARM, and as a knife points. The strips hang to the world's floor by themselves.
			Piece.Stands = FTransform(Way.GetSafeNormal(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), Ask.At);
			Piece.LengthCm = Ask.LengthCm;
		}
	}
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

namespace CataclysmDeathSignFile
{
	/** What `HEWS` in `tools/generate_death_signs.py` calls `Kind`: the arm is told it by its `Bend`, the weapon in its fist by its own number. */
	constexpr float KindStabs = 1.0f;
	constexpr float KindHolds = 2.0f;

	/** The weapon in the fist of `Arm`, as large as the user holds it. `Path` must live until the look is made. */
	void PutInTheFist(TArray<FCataclysmModelPiece>& Pieces, const FCataclysmModelPiece& Arm, const UStaticMeshComponent& Weapon, FString& Path)
	{
		/** A small weapon would not be seen, a greataxe would be longer than the arm. */
		constexpr double LeastCm = 55.0;
		constexpr double MostCm = 130.0;
		const UStaticMesh* Model = Weapon.GetStaticMesh();
		if (!Model)
		{
			return;
		}
		Path = Model->GetPathName();
		const FBox Whole = Model->GetBoundingBox();
		const float EndCm = FCataclysmSkillBodies::StrikingEndCm(Weapon);
		const double Drawn = FMath::Abs(EndCm * Weapon.GetComponentScale().Z);
		const double Times = FMath::Clamp(Drawn, LeastCm, MostCm) / FMath::Max(FMath::Abs(EndCm), 1.0f);
		FCataclysmModelPiece Copy = Arm;
		Copy.Model = *Path;
		Copy.Material = FCataclysmDeathSigns::CopyMaterial;
		Copy.SizeCm = static_cast<float>(Weapon.GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z);
		Copy.Bend = static_cast<float>(EndCm < 0.0f ? -Times : Times);
		Copy.Own = (Whole.GetSize().X >= Whole.GetSize().Y ? 0.25f : 0.75f) + (Arm.Bend == KindStabs ? 1.0f : 0.0f);
		Pieces.Add(Copy);
	}
}

ACataclysmModelLook* FCataclysmDeathSigns::ArmOutOf(const AActor& User, const FVector& At, const FVector& Toward, const UStaticMeshComponent* Weapon)
{
	using namespace CataclysmDeathSignFile;
	constexpr float LongCm = 105.0f;
	constexpr float InAllSeconds = 0.95f;
	const FFiles& Its = Files[static_cast<int32>(ECataclysmDeathSign::Arm)];
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece Arm;
	Arm.Model = Its.Model;
	Arm.Material = Its.Material;
	Arm.Stands = FTransform((Toward - At).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector).ToOrientationQuat(), At);
	// THE BLOW HAS LANDED ALREADY as this is asked for.
	Arm.LateSeconds = 0.06f - ArmStruckAfterSeconds;
	Arm.Seconds = InAllSeconds;
	Arm.LengthCm = LongCm;
	float FloorZ = 0.0f;
	// WITH NO FLOOR FOUND its bones fall as far as from the top of a trap.
	Arm.SizeCm = CataclysmEffectPlacement::FloorSurfaceUnder(User.GetWorld(), At, FloorZ) ? FMath::Max(0.0f, static_cast<float>(At.Z) - FloorZ) : 30.0f;
	Pieces.Add(Arm);
	FString WeaponPath;
	if (Weapon)
	{
		PutInTheFist(Pieces, Arm, *Weapon, WeaponPath);
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathSigns::PaleHandAt(const AActor& User, const ACharacter& Enemy, const FVector& From, const UStaticMeshComponent* Weapon)
{
	using namespace CataclysmDeathSignFile;
	constexpr float LongCm = 85.0f;
	constexpr float InAllSeconds = 0.44f;
	constexpr float SeenBeforeSeconds = 0.10f;
	/** From the elbow to the blade's point as it is in, and how far the point has risen by then: `HEWS` turns the arm by 0.28 at last. */
	constexpr double ReachCm = 125.0;
	constexpr double RisesCm = 36.0;
	constexpr double BesideCm = 26.0;
	const FVector Way = (Enemy.GetActorLocation() - From).GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FFiles& Its = Files[static_cast<int32>(ECataclysmDeathSign::Arm)];
	TArray<FCataclysmModelPiece> Pieces;
	FCataclysmModelPiece Arm;
	Arm.Model = Its.Model;
	Arm.Material = Its.Material;
	// AT THE USER'S OTHER SIDE: the dagger is in the right hand.
	Arm.Stands = FTransform(Way.ToOrientationQuat(), Enemy.GetActorLocation() - Way * ReachCm - FVector::CrossProduct(FVector::UpVector, Way) * BesideCm -
														 FVector(0.0, 0.0, RisesCm));
	Arm.LateSeconds = SeenBeforeSeconds - ArmStruckAfterSeconds;
	Arm.Seconds = InAllSeconds;
	Arm.LengthCm = LongCm;
	Arm.Bend = KindStabs;
	Pieces.Add(Arm);
	FString WeaponPath;
	if (Weapon)
	{
		PutInTheFist(Pieces, Arm, *Weapon, WeaponPath);
	}
	return ACataclysmModelLook::Show(User, Pieces);
}

ACataclysmModelLook* FCataclysmDeathSigns::HandsAtTheAnkles(const AActor& User, const ACharacter& Enemy, const FVector& Lies)
{
	using namespace CataclysmDeathSignFile;
	constexpr float LongCm = 80.0f;
	/** The hand's middle over the floor. */
	constexpr double AnkleCm = 11.0;
	constexpr float SecondLateSeconds = 0.07f;
	const UCapsuleComponent* Capsule = Enemy.GetCapsuleComponent();
	const USkeletalMeshComponent* Body = Enemy.GetMesh();
	const FVector Floor = FCataclysmBodySlide::SeenAt(Enemy) - FVector(0.0, 0.0, Capsule ? Capsule->GetScaledCapsuleHalfHeight() : 90.0f);
	const FVector Along = Lies.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
	const FFiles& Its = Files[static_cast<int32>(ECataclysmDeathSign::Arm)];
	TArray<FCataclysmModelPiece> Pieces;
	for (int32 Which = 0; Which < 2; ++Which)
	{
		// AT ITS OWN FEET, and at the sides of a body that has none of that name.
		const FName Foot = FCataclysmBodyBones::Find(Body, Which == 0 ? ECataclysmBodyPart::LeftFoot : ECataclysmBodyPart::RightFoot);
		const FVector Side = Enemy.GetActorRightVector() * (Which == 0 ? -0.4 : 0.4) * (Capsule ? Capsule->GetScaledCapsuleRadius() : 35.0f);
		FVector At = Foot.IsNone() ? Floor + Side : Body->GetBoneLocation(Foot);
		At.Z = Floor.Z + AnkleCm;
		FCataclysmModelPiece& Arm = Pieces.AddDefaulted_GetRef();
		Arm.Model = Its.Model;
		Arm.Material = Its.Material;
		// ONE FROM EACH END of the grave.
		Arm.Stands = FTransform((Which == 0 ? Along : -Along).ToOrientationQuat(), At);
		Arm.LateSeconds = Which * SecondLateSeconds;
		Arm.LengthCm = LongCm;
		Arm.Bend = KindHolds;
	}
	FCataclysmModelHold Holds;
	Holds.On = FCataclysmBodySlide::HangsOn(Enemy);
	return ACataclysmModelLook::Show(User, Pieces, Holds);
}

USkeletalMeshComponent* FCataclysmDeathSigns::SoulOutOf(ACharacter& Enemy, const FVector& Away)
{
	USkeletalMeshComponent* Body = Enemy.GetMesh();
	USkeletalMesh* Model = Body ? Body->GetSkeletalMeshAsset() : nullptr;
	UMaterialInterface* Material = Model ? FCataclysmReadyAssets::Get<UMaterialInterface>(SoulMaterial) : nullptr;
	if (!Material)
	{
		return nullptr;
	}
	USkeletalMeshComponent* Soul = NewObject<USkeletalMeshComponent>(&Enemy);
	Soul->SetSkeletalMeshAsset(Model);
	Soul->SetupAttachment(Body);
	Soul->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Soul->SetCastShadow(false);
	Soul->SetGenerateOverlapEvents(false);
	Soul->SetCanEverAffectNavigation(false);
	// IT HANGS OUT OF THE BODY'S OWN BOX.
	Soul->SetBoundsScale(2.0f);
	Soul->RegisterComponent();
	Soul->SetLeaderPoseComponent(Body);
	UMaterialInstanceDynamic* Paint = UMaterialInstanceDynamic::Create(Material, Soul);
	const FBox Made = Model->GetImportedBounds().GetBox();
	Paint->SetScalarParameterValue(CataclysmDeathSignFile::Bottom, static_cast<float>(Made.Min.Z));
	Paint->SetScalarParameterValue(CataclysmDeathSignFile::Tall, static_cast<float>(Made.GetSize().Z));
	Paint->SetScalarParameterValue(TEXT("World"), Enemy.GetSimpleCollisionHalfHeight() * 2.0f);
	Paint->SetScalarParameterValue(ACataclysmModelLook::BornAt, CataclysmDeathSignFile::NowIn(*Body));
	Paint->SetVectorParameterValue(TEXT("Away"), FLinearColor(Away.GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector)));
	for (int32 Slot = 0; Slot < Soul->GetNumMaterials(); ++Slot)
	{
		Soul->SetMaterial(Slot, Paint);
	}
	return Soul;
}

void FCataclysmDeathSigns::PutTheSoulBack(USkeletalMeshComponent& Soul)
{
	if (UMaterialInstanceDynamic* Paint = Cast<UMaterialInstanceDynamic>(Soul.GetMaterial(0)))
	{
		Paint->SetScalarParameterValue(ACataclysmModelLook::ClosesAt, CataclysmDeathSignFile::NowIn(Soul));
	}
	if (UWorld* World = Soul.GetWorld())
	{
		FTimerHandle Gone;
		World->GetTimerManager().SetTimer(Gone, FTimerDelegate::CreateWeakLambda(&Soul, [&Soul] { Soul.DestroyComponent(); }), SoulGoesSeconds,
										  /*bLoop=*/false);
	}
}

void FCataclysmDeathSigns::PaleEdge(const ACharacter& Body, float Seconds)
{
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(EdgeMaterial);
	const UWorld* World = Body.GetWorld();
	if (!Material || !World)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	for (UStaticMeshComponent* Weapon : CataclysmDeathSignFile::WeaponsOf(Body))
	{
		const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Weapon, *Material, OnTheEdge);
		if (!Paint)
		{
			continue;
		}
		const FBox Whole = Weapon->GetStaticMesh()->GetBoundingBox();
		const bool bWideAlongX = Whole.GetSize().X >= Whole.GetSize().Y;
		const float Hand = static_cast<float>(Weapon->GetRelativeTransform().InverseTransformPosition(FVector::ZeroVector).Z);
		Paint.SetScalarParameterValue(TEXT("Hand"), Hand);
		Paint.SetScalarParameterValue(TEXT("Ends"), Hand + FCataclysmSkillBodies::StrikingEndCm(*Weapon));
		Paint.SetScalarParameterValue(TEXT("Half"), static_cast<float>(bWideAlongX ? Whole.GetExtent().X : Whole.GetExtent().Y));
		Paint.SetVectorParameterValue(TEXT("Middle"), FLinearColor(Whole.GetCenter()));
		Paint.SetVectorParameterValue(TEXT("Across"), FLinearColor(bWideAlongX ? FVector::ForwardVector : FVector::RightVector));
		Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, Now);
		Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Now + Seconds);
		CataclysmDeathSignFile::TakeTheEdgeOffWhenGone(*Weapon, Paint);
	}
}

void FCataclysmDeathSigns::EndPaleEdge(const ACharacter& Body)
{
	for (UStaticMeshComponent* Weapon : CataclysmDeathSignFile::WeaponsOf(Body))
	{
		UMaterialInterface* Material = UCataclysmBodyLayers::Has(*Weapon, OnTheEdge) ? FCataclysmReadyAssets::Get<UMaterialInterface>(EdgeMaterial) : nullptr;
		const FCataclysmLayerPaint Paint = Material ? UCataclysmBodyLayers::PutOn(*Weapon, *Material, OnTheEdge) : FCataclysmLayerPaint();
		const float Now = Body.GetWorld() ? static_cast<float>(Body.GetWorld()->GetTimeSeconds()) : 0.0f;
		if (Paint && Paint.K2_GetScalarParameterValue(ACataclysmModelLook::ClosesAt) > Now)
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, Now);
			CataclysmDeathSignFile::TakeTheEdgeOffWhenGone(*Weapon, Paint);
		}
	}
}

bool FCataclysmDeathSigns::Dull(const ACharacter& Body)
{
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(DullMaterial);
	const UWorld* World = Body.GetWorld();
	bool bAny = false;
	for (UStaticMeshComponent* Weapon : CataclysmDeathSignFile::WeaponsOf(Body))
	{
		if (!Material || !World)
		{
			continue;
		}
		const bool bNew = !UCataclysmBodyLayers::Has(*Weapon, Dulled);
		const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Weapon, *Material, Dulled);
		if (Paint && bNew)
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::BornAt, static_cast<float>(World->GetTimeSeconds()));
			bAny = true;
		}
		// JUST LOSING IT, because the aura was switched off and on at once: it stays, and nothing darkens anew.
		else if (Paint && Paint.K2_GetScalarParameterValue(ACataclysmModelLook::ClosesAt) < CataclysmDeathSignFile::Never)
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, CataclysmDeathSignFile::Never);
			bAny = true;
		}
	}
	return bAny;
}

void FCataclysmDeathSigns::EndDull(const ACharacter& Body)
{
	/** As long as the material takes to go. */
	constexpr float GoesSeconds = 0.4f;
	UMaterialInterface* Material = FCataclysmReadyAssets::Get<UMaterialInterface>(DullMaterial);
	UWorld* World = Body.GetWorld();
	for (UStaticMeshComponent* Weapon : CataclysmDeathSignFile::WeaponsOf(Body))
	{
		if (!Material || !World || !UCataclysmBodyLayers::Has(*Weapon, Dulled))
		{
			continue;
		}
		if (const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::PutOn(*Weapon, *Material, Dulled))
		{
			Paint.SetScalarParameterValue(ACataclysmModelLook::ClosesAt, static_cast<float>(World->GetTimeSeconds()));
		}
		FTimerHandle Then;
		World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(Weapon, [Weapon, Material]
		{
			// NOT WHEN IT HAS BEEN DULLED AGAIN SINCE, or was and has begun to lose it later than this one: that one's own end takes it off.
			const FCataclysmLayerPaint Paint = UCataclysmBodyLayers::Has(*Weapon, Dulled) ? UCataclysmBodyLayers::PutOn(*Weapon, *Material, Dulled) : FCataclysmLayerPaint();
			const float Now = static_cast<float>(Weapon->GetWorld()->GetTimeSeconds());
			if (Paint && Paint.K2_GetScalarParameterValue(ACataclysmModelLook::ClosesAt) + GoesSeconds <= Now + 0.02f)
			{
				UCataclysmBodyLayers::TakeOff(*Weapon, Dulled);
			}
		}), GoesSeconds, /*bLoop=*/false);
	}
}

float FCataclysmDeathSigns::RimeFor(float SlowPercent)
{
	return SlowPercent <= 0.0f ? 0.0f : SlowPercent < 30.0f ? 0.08f : SlowPercent < 50.0f ? 0.28f : 0.52f;
}

void FCataclysmDeathSigns::Rime(USkeletalMeshComponent& Body, float Share, float Seconds)
{
	using namespace CataclysmDeathSignFile;
	const FCataclysmLayerPaint Layer = Share > 0.0f ? LayerOn(Body) : FCataclysmLayerPaint();
	if (!Layer)
	{
		return;
	}
	const float Now = NowIn(Body);
	float Reaches = 0.0f;
	if (Layer.K2_GetScalarParameterValue(RimeTo) > 0.0f && Layer.K2_GetScalarParameterValue(RimeEnds) > Now)
	{
		// FROM WHERE IT IS NOW, also in the middle of its climb.
		const float Left = 1.0f - FMath::Clamp((Now - Layer.K2_GetScalarParameterValue(RimeFrom)) / RimeClimbsSeconds, 0.0f, 1.0f);
		Reaches = FMath::Lerp(Layer.K2_GetScalarParameterValue(RimeWas), Layer.K2_GetScalarParameterValue(RimeTo), 1.0f - Left * Left);
	}
	Layer.SetScalarParameterValue(RimeWas, Reaches);
	Layer.SetScalarParameterValue(RimeTo, Share);
	Layer.SetScalarParameterValue(RimeFrom, Now);
	Layer.SetScalarParameterValue(RimeEnds, Seconds > 0.0f ? Now + Seconds : Never);
	TakeOffWhenAllAreGone(Body);
}

void FCataclysmDeathSigns::EndRime(USkeletalMeshComponent& Body)
{
	CataclysmDeathSignFile::EndNow(Body, CataclysmDeathSignFile::RimeTo, CataclysmDeathSignFile::RimeEnds);
}

void FCataclysmDeathSigns::Rot(USkeletalMeshComponent& Body, const FVector& WoundAt, float ReachesCm, float Seconds)
{
	using namespace CataclysmDeathSignFile;
	const FCataclysmLayerPaint Layer = ReachesCm > 0.0f ? LayerOn(Body) : FCataclysmLayerPaint();
	if (!Layer)
	{
		return;
	}
	const float Now = NowIn(Body);
	Layer.SetVectorParameterValue(Wound, FLinearColor(OnTheModel(Body, WoundAt)));
	// IN THE MODEL'S OWN CENTIMETRES, which a scaled creature draws larger or smaller.
	Layer.SetScalarParameterValue(RotCm, ReachesCm / FMath::Max(static_cast<float>(Body.GetComponentScale().Z), 0.01f));
	Layer.SetScalarParameterValue(RotFrom, Now);
	Layer.SetScalarParameterValue(RotEnds, Seconds > 0.0f ? Now + Seconds : Never);
	TakeOffWhenAllAreGone(Body);
}

void FCataclysmDeathSigns::EndRot(USkeletalMeshComponent& Body)
{
	CataclysmDeathSignFile::EndNow(Body, CataclysmDeathSignFile::RotCm, CataclysmDeathSignFile::RotEnds);
}

bool FCataclysmDeathSigns::Ash(USkeletalMeshComponent& Body, float Seconds)
{
	using namespace CataclysmDeathSignFile;
	const FCataclysmLayerPaint Layer = LayerOn(Body);
	if (!Layer)
	{
		return false;
	}
	const float Now = NowIn(Body);
	const float Ends = Layer.K2_GetScalarParameterValue(AshEnds);
	const bool bThere = Layer.K2_GetScalarParameterValue(AshTo) > 0.0f;
	if (!bThere || Ends <= Now)
	{
		// FROM WHERE IT STANDS, also while it goes. As the material has it.
		const float Climbed = bThere
			? FMath::Clamp(Layer.K2_GetScalarParameterValue(AshWas) + (Ends - Layer.K2_GetScalarParameterValue(AshFrom)) / AshClimbsSeconds, 0.0f, 1.0f)
			: 0.0f;
		const float Went = bThere ? (Now - Ends) / AshGoesSeconds : 0.0f;
		Layer.SetScalarParameterValue(AshWas, FMath::Max(0.0f, Climbed - Went));
		Layer.SetScalarParameterValue(AshTo, 1.0f);
		Layer.SetScalarParameterValue(AshFrom, Now);
	}
	Layer.SetScalarParameterValue(AshEnds, Seconds > 0.0f ? Now + Seconds : Never);
	TakeOffWhenAllAreGone(Body);
	return true;
}

void FCataclysmDeathSigns::EndAsh(USkeletalMeshComponent& Body)
{
	CataclysmDeathSignFile::EndNow(Body, CataclysmDeathSignFile::AshTo, CataclysmDeathSignFile::AshEnds);
}

namespace CataclysmDeathSignFile
{
	const FName WindsFrom(TEXT("From"));
	const FName DropsFrom(TEXT("Ends"));

	/** Where a part of this body lies on the model as it was made; unset when it has none. */
	TOptional<FVector> MadeAt(const USkeletalMesh& Model, ECataclysmBodyPart Part)
	{
		const FReferenceSkeleton& Bones = Model.GetRefSkeleton();
		const int32 Index = Bones.FindBoneIndex(FCataclysmBodyBones::Find(Bones, Part));
		return Index == INDEX_NONE ? TOptional<FVector>() : FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Index).GetLocation();
	}

	/** Takes the linen off once it has dropped, unless it was wound anew since. */
	void TakeTheShroudOffWhenDropped(USkeletalMeshComponent& Body)
	{
		if (!UCataclysmBodyLayers::Has(Body, FCataclysmDeathSigns::WoundRound))
		{
			return;
		}
		UMaterialInterface* const Material = FCataclysmReadyAssets::Get<UMaterialInterface>(FCataclysmDeathSigns::ShroudMaterial);
		const FCataclysmLayerPaint Layer = Material ? UCataclysmBodyLayers::PutOn(Body, *Material, FCataclysmDeathSigns::WoundRound) : FCataclysmLayerPaint();
		if (Layer && Layer.K2_GetScalarParameterValue(DropsFrom) + FCataclysmDeathSigns::ShroudDropsSeconds <= NowIn(Body))
		{
			UCataclysmBodyLayers::TakeOff(Body, FCataclysmDeathSigns::WoundRound);
		}
	}
}

TArray<FCataclysmShroudLine> FCataclysmDeathSigns::ShroudLines(const USkeletalMesh& Model)
{
	using namespace CataclysmDeathSignFile;
	using EPart = ECataclysmBodyPart;
	const TOptional<FVector> Thighs[] = {MadeAt(Model, EPart::LeftThigh), MadeAt(Model, EPart::RightThigh)};
	TOptional<FVector> Hips = MadeAt(Model, EPart::Hips);
	TOptional<FVector> Neck = MadeAt(Model, EPart::Neck);
	if (Thighs[0] && Thighs[1])
	{
		Hips = (*Thighs[0] + *Thighs[1]) * 0.5;
	}
	if (!Hips || !Neck)
	{
		// A BODY WITHOUT THOSE BONES is wound round its middle, upright.
		const FBox Made = Model.GetImportedBounds().GetBox();
		const FVector Middle = Made.GetCenter();
		Hips = FVector(Middle.X, Middle.Y, Made.Min.Z + Made.GetSize().Z * 0.2);
		Neck = FVector(Middle.X, Middle.Y, Made.Min.Z + Made.GetSize().Z * 0.8);
	}
	TArray<FCataclysmShroudLine> Lines{{TEXT("Hips"), TEXT("Neck"), *Hips, *Neck}};
	const struct
	{
		const TCHAR* From;
		const TCHAR* To;
		EPart Begins;
		EPart Ends;
	} Limbs[] = {{TEXT("LeftShoulder"), TEXT("LeftElbow"), EPart::LeftUpperArm, EPart::LeftForearm},
				 {TEXT("RightShoulder"), TEXT("RightElbow"), EPart::RightUpperArm, EPart::RightForearm},
				 {TEXT("LeftHip"), TEXT("LeftKnee"), EPart::LeftThigh, EPart::LeftShin},
				 {TEXT("RightHip"), TEXT("RightKnee"), EPart::RightThigh, EPart::RightShin}};
	for (const auto& Limb : Limbs)
	{
		const TOptional<FVector> Begins = MadeAt(Model, Limb.Begins);
		const TOptional<FVector> Ends = MadeAt(Model, Limb.Ends);
		const bool bHas = Begins && Ends;
		// ONE IT HAS NOT is of no length, and the material leaves it out.
		Lines.Add({Limb.From, Limb.To, bHas ? *Begins : FVector::ZeroVector, bHas ? *Ends : FVector::ZeroVector});
	}
	return Lines;
}

bool FCataclysmDeathSigns::Shroud(USkeletalMeshComponent& Body)
{
	using namespace CataclysmDeathSignFile;
	UMaterialInterface* const Material = FCataclysmReadyAssets::Get<UMaterialInterface>(ShroudMaterial);
	const USkeletalMesh* const Model = Body.GetSkeletalMeshAsset();
	if (!Material || !Model)
	{
		return false;
	}
	const bool bNew = !UCataclysmBodyLayers::Has(Body, WoundRound);
	const FCataclysmLayerPaint Layer = UCataclysmBodyLayers::PutOn(Body, *Material, WoundRound);
	if (!Layer)
	{
		return false;
	}
	const float Now = NowIn(Body);
	if (bNew)
	{
		for (const FCataclysmShroudLine& Line : ShroudLines(*Model))
		{
			Layer.SetVectorParameterValue(Line.From, FLinearColor(Line.Begins));
			Layer.SetVectorParameterValue(Line.To, FLinearColor(Line.Ends));
		}
	}
	// A SKILL THAT IS SHOWN ANEW ends its look and begins it in one moment: the linen stays as it is wound.
	if (bNew || Layer.K2_GetScalarParameterValue(DropsFrom) < Now)
	{
		Layer.SetScalarParameterValue(WindsFrom, Now);
	}
	Layer.SetScalarParameterValue(DropsFrom, Never);
	return true;
}

void FCataclysmDeathSigns::EndShroud(USkeletalMeshComponent& Body)
{
	using namespace CataclysmDeathSignFile;
	UMaterialInterface* const Material = FCataclysmReadyAssets::Get<UMaterialInterface>(ShroudMaterial);
	if (!Material || !UCataclysmBodyLayers::Has(Body, WoundRound))
	{
		return;
	}
	const FCataclysmLayerPaint Layer = UCataclysmBodyLayers::PutOn(Body, *Material, WoundRound);
	const float Now = NowIn(Body);
	UWorld* const World = Body.GetWorld();
	if (!Layer || !World || Layer.K2_GetScalarParameterValue(DropsFrom) <= Now)
	{
		return;
	}
	Layer.SetScalarParameterValue(DropsFrom, Now);
	FTimerHandle Then;
	World->GetTimerManager().SetTimer(Then, FTimerDelegate::CreateWeakLambda(&Body, [&Body] { TakeTheShroudOffWhenDropped(Body); }),
									  ShroudDropsSeconds + 0.05f, /*bLoop=*/false);
}
