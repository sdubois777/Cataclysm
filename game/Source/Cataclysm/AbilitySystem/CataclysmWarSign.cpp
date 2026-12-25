// Copyright Stephen Dubois. All Rights Reserved.

#include "AbilitySystem/CataclysmWarSign.h"

#include "AbilitySystem/CataclysmEffectPlacement.h"
#include "AbilitySystem/CataclysmWarPaint.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "Character/CataclysmWarCreatureCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "AnimationRuntime.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Character.h"

namespace CataclysmWarSignFile
{
	struct FFiles
	{
		const TCHAR* Model;
		const TCHAR* Material;
	};

	constexpr FFiles PlatesIron{TEXT("/Game/Effects/Meshes/SM_War_PlatesIron.SM_War_PlatesIron"), TEXT("/Game/Effects/Materials/M_War_Plates.M_War_Plates")};
	constexpr FFiles PlatesHide{TEXT("/Game/Effects/Meshes/SM_War_PlatesHide.SM_War_PlatesHide"), PlatesIron.Material};
	constexpr FFiles PlatesShell{TEXT("/Game/Effects/Meshes/SM_War_PlatesShell.SM_War_PlatesShell"), PlatesIron.Material};
	constexpr FFiles EarthShin{TEXT("/Game/Effects/Meshes/SM_War_EarthShin.SM_War_EarthShin"), TEXT("/Game/Effects/Materials/M_War_Earth.M_War_Earth")};
	constexpr FFiles EarthThigh{TEXT("/Game/Effects/Meshes/SM_War_EarthThigh.SM_War_EarthThigh"), EarthShin.Material};
	constexpr FFiles IronBolt{TEXT("/Game/Effects/Meshes/SM_War_IronBolt.SM_War_IronBolt"), TEXT("/Game/Effects/Materials/M_War_Iron.M_War_Iron")};
	constexpr FFiles IronStake{TEXT("/Game/Effects/Meshes/SM_War_IronStake.SM_War_IronStake"), IronBolt.Material};
	constexpr FFiles IronSpike{TEXT("/Game/Effects/Meshes/SM_War_IronSpike.SM_War_IronSpike"), IronBolt.Material};
	constexpr FFiles Leather{TEXT("/Game/Effects/Meshes/SM_War_LeatherEnds.SM_War_LeatherEnds"), TEXT("/Game/Effects/Materials/M_War_Leather.M_War_Leather")};
	constexpr FFiles Cloth{TEXT("/Game/Effects/Meshes/SM_War_BannerStrips.SM_War_BannerStrips"), TEXT("/Game/Effects/Materials/M_War_Cloth.M_War_Cloth")};
	constexpr FFiles Cut{TEXT("/Game/Effects/Meshes/SM_War_OpenCut.SM_War_OpenCut"), TEXT("/Game/Effects/Materials/M_War_Cut.M_War_Cut")};
	constexpr FFiles RoundShield{TEXT("/Game/Effects/Meshes/SM_War_RoundShield.SM_War_RoundShield"), TEXT("/Game/Effects/Materials/M_War_RoundShield.M_War_RoundShield")};
	constexpr FFiles StuckSword{TEXT("/Game/Effects/Meshes/SM_War_ThrownSword.SM_War_ThrownSword"), TEXT("/Game/Effects/Materials/M_War_Blade.M_War_Blade")};

	/** How many plates there are, and how many lumps of clay one shin carries to the ankle and to the knee, and one thigh. */
	constexpr int32 AllPlates = 8;
	constexpr int32 ToTheAnkle = 5;
	constexpr int32 ToTheKnee = 12;
	constexpr int32 OnTheThigh = 8;

	/** THE MODELS ARE MADE FOR THE PLAYER'S BODY: these are its measures, and a body with a shin twice as long gets clay twice as large. */
	constexpr double ShinCm = 42.0;
	constexpr double ThighCm = 44.0;
	constexpr double ForearmCm = 26.0;
	constexpr double HalfShouldersCm = 19.0;
	constexpr double AnkleCm = 8.0;

	using EBone = ECataclysmBodyPart;

	/** A body's parts, in the world. Left first, then right. */
	struct FBody
	{
		USceneComponent* On = nullptr;
		bool bBones = false;
		FVector Ahead = FVector::ForwardVector;
		FVector Right = FVector::RightVector;
		FVector Shoulders[2];
		FVector Elbows[2];
		FVector Hands[2];
		FVector Hips[2];
		FVector Knees[2];
		FVector Feet[2];

		/** What a part hangs on: its bone, or the whole body when that has none. */
		FCataclysmModelHold Hold(EBone Part) const
		{
			return {On, bBones ? FCataclysmBodyBones::Find(Cast<USkinnedMeshComponent>(On), Part) : NAME_None};
		}
	};

	constexpr EBone Forearms[] = {EBone::LeftForearm, EBone::RightForearm};
	constexpr EBone Shins[] = {EBone::LeftShin, EBone::RightShin};
	constexpr EBone Thighs[] = {EBone::LeftThigh, EBone::RightThigh};

	/** From its bones, whatever its maker calls them (`FCataclysmBodyBones`). False when one of them is missing. */
	bool FromBones(const AActor& Of, FBody& Body)
	{
		const ACharacter* Character = Cast<ACharacter>(&Of);
		USkeletalMeshComponent* Mesh = Character ? Character->GetMesh() : nullptr;
		if (!Mesh || FCataclysmBodyBones::Find(Mesh, EBone::Chest).IsNone())
		{
			return false;
		}
		const auto Find = [Mesh](EBone Part, FVector& Out)
		{
			const FName Bone = FCataclysmBodyBones::Find(Mesh, Part);
			Out = Mesh->GetSocketLocation(Bone);
			return !Bone.IsNone();
		};
		bool bAll = true;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			bAll &= Find(Side ? EBone::RightUpperArm : EBone::LeftUpperArm, Body.Shoulders[Side]) && Find(Forearms[Side], Body.Elbows[Side])
				&& Find(Side ? EBone::RightHand : EBone::LeftHand, Body.Hands[Side]) && Find(Thighs[Side], Body.Hips[Side])
				&& Find(Shins[Side], Body.Knees[Side]) && Find(Side ? EBone::RightFoot : EBone::LeftFoot, Body.Feet[Side]);
		}
		Body.On = Mesh;
		return bAll;
	}

	/** A guess from its height, for what has no such bones: a ghost, a floating thing, one that stands on the floor. */
	void FromHeight(const AActor& Of, FBody& Body)
	{
		float RadiusCm = 0.0f;
		float HalfCm = 0.0f;
		Of.GetSimpleCollisionCylinder(RadiusCm, HalfCm);
		const double High = FMath::Max(2.0 * HalfCm, 60.0);
		const double Wide = FMath::Max<double>(RadiusCm, 0.15 * High);
		const FVector Base = FCataclysmBodySlide::SeenAt(Of) - FVector(0.0, 0.0, HalfCm);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const auto At = [&](double OutShare, double UpShare)
			{
				return Base + Body.Right * ((Side ? 1.0 : -1.0) * OutShare * Wide) + FVector(0.0, 0.0, UpShare * High);
			};
			Body.Shoulders[Side] = At(0.6, 0.80);
			Body.Elbows[Side] = At(0.9, 0.66);
			Body.Hands[Side] = At(0.95, 0.52);
			Body.Hips[Side] = At(0.35, 0.52);
			Body.Knees[Side] = At(0.35, 0.28);
			Body.Feet[Side] = At(0.35, 0.05);
		}
		Body.On = FCataclysmBodySlide::HangsOn(Of);
	}

	FBody Measure(const AActor& Of)
	{
		FBody Body;
		Body.Ahead = Of.GetActorForwardVector().GetSafeNormal2D(UE_SMALL_NUMBER, FVector::ForwardVector);
		Body.Right = FVector::UpVector ^ Body.Ahead;
		Body.bBones = FromBones(Of, Body);
		if (!Body.bBones)
		{
			FromHeight(Of, Body);
		}
		return Body;
	}

	/** So many times as large as it was made. */
	double Times(const FVector& From, const FVector& To, double MadeCm)
	{
		return FMath::Clamp(FVector::Dist(From, To) / MadeCm, 0.5, 6.0);
	}

	/** One model whose own up is `Up` exactly and whose front is as near to `Front` as that allows. */
	FTransform Standing(const FVector& At, const FVector& Up, const FVector& Front, double Scale)
	{
		return FTransform(FRotationMatrix::MakeFromZX(Up, Front).ToQuat(), At, FVector(Scale));
	}

	/** How long each still needs once it is told to go. Its material holds the same number (`CLOSING` in `tools/war_sign_moves.py`). */
	float ClosingSecondsOf(ECataclysmWarSign Sign)
	{
		switch (Sign)
		{
		case ECataclysmWarSign::Plates:
		case ECataclysmWarSign::OnePlate: return 1.5f;
		case ECataclysmWarSign::Earth: return 0.7f;
		case ECataclysmWarSign::Bolt:
		case ECataclysmWarSign::Stake:
		case ECataclysmWarSign::Spike:
		case ECataclysmWarSign::StuckSword: return 0.9f;
		case ECataclysmWarSign::RoundShield: return 1.0f;
		default: return 0.6f;
		}
	}

	/** HOW THE SMALL SHIELD WAS MADE: its middle so far along its own x, which is the way it faces, and so far from there to its rim. */
	constexpr double RoundShieldAheadCm = 33.0;
	constexpr double RoundShieldRadiusCm = 21.6;

	/** The small round shield: at the end of the forearm in a free fist, else on the outside of the forearm, clear of the weapon in the hand. */
	FTransform RoundShieldOn(const AActor& Bearer, const FBody& Body)
	{
		const FVector Arm = (Body.Hands[0] - Body.Elbows[0]).GetSafeNormal(UE_SMALL_NUMBER, Body.Ahead);
		const double ArmTimes = Times(Body.Hands[0], Body.Elbows[0], ForearmCm);
		if (!FCataclysmWarPaint::ShieldOf(Bearer))
		{
			return FTransform(FRotationMatrix::MakeFromXZ(Arm, FVector::UpVector + 0.3 * Body.Ahead).ToQuat(), Body.Elbows[0], FVector(ArmTimes));
		}
		const FVector Beside = FVector::VectorPlaneProject(-Body.Right, Arm).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
		const FVector Middle = Body.Elbows[0] + Arm * (0.55 * ForearmCm * ArmTimes) + Beside * (9.0 * ArmTimes);
		return FTransform(FRotationMatrix::MakeFromXZ(Beside, FVector::UpVector + 0.3 * Body.Ahead).ToQuat(),
						  Middle - Beside * (RoundShieldAheadCm * ArmTimes), FVector(ArmTimes));
	}

	/** How far down the floor is, as a material counts: before the model was made larger. */
	float HighOverTheFloor(const AActor& On, const FTransform& Stands)
	{
		float FloorZ = 0.0f;
		if (!CataclysmEffectPlacement::FloorSurfaceUnder(On.GetWorld(), Stands.GetLocation(), FloorZ))
		{
			FloorZ = static_cast<float>(On.GetActorLocation().Z - On.GetSimpleCollisionHalfHeight());
		}
		return static_cast<float>(FMath::Max(Stands.GetLocation().Z - FloorZ, 0.0) / Stands.GetScale3D().Z);
	}

	/** Round the chest: the zero of what is made for one is so far under the shoulders. */
	constexpr double UnderTheShouldersCm = 46.0;

	/** The chest that the models are made for, laid onto this body's. */
	struct FChest
	{
		FCataclysmBodyTrunk Trunk;
		/** Between the shoulders. ON ONE THAT GOES ON FOUR LEGS so far over them that the front of what is worn comes to lie on its back: that lies far
		 *  higher over the joints of the shoulders than a man's breast lies before them. */
		FVector Middle = FVector::ZeroVector;
		double Times = 1.0;
		/** Of a level body: how far its back is over the line of its trunk, as a share of that. */
		double Back = FCataclysmBodyTrunk::BackOverTheLine;
		/** How far a cut lies before `Middle`, on the chest the models are made for. */
		double CutAheadCm = 17.5;
	};

	/**
	 * Whether its head hangs lower than its shoulders as it was made, as an Imp's does. ITS BREAST IS DRAWN IN THEN: 5 to 8 cm before the line from hips to
	 * shoulders on all ten Imps, where a man's is 17 (measured 2026-12-24). As it was made and not as it stands now, so that nobody who bends down counts.
	 */
	bool HangsItsHead(const FBody& Body)
	{
		const USkeletalMeshComponent* const Skin = Cast<USkeletalMeshComponent>(Body.On);
		const USkeletalMesh* const Model = Skin ? Skin->GetSkeletalMeshAsset() : nullptr;
		if (!Model)
		{
			return false;
		}
		const FReferenceSkeleton& Bones = Model->GetRefSkeleton();
		const int32 Head = Bones.FindBoneIndex(FCataclysmBodyBones::Find(Bones, EBone::Head));
		const int32 Shoulder = Bones.FindBoneIndex(FCataclysmBodyBones::Find(Bones, EBone::LeftUpperArm));
		return Head != INDEX_NONE && Shoulder != INDEX_NONE
			&& FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Head).GetLocation().Z < FAnimationRuntime::GetComponentSpaceTransformRefPose(Bones, Shoulder).GetLocation().Z;
	}

	/** THE STARVED HOUND'S BACK IS LOWER than those of the others: 0.34 where a cut lies, theirs 0.41 to 0.49, and none of its bones says so. */
	double BackOf(const FBody& Body)
	{
		constexpr double StarvedBack = 0.30;
		const USkeletalMeshComponent* const Skin = Cast<USkeletalMeshComponent>(Body.On);
		const USkeletalMesh* const Model = Skin ? Skin->GetSkeletalMeshAsset() : nullptr;
		return Model && Model->GetFName() == FName(TEXT("SK_Hound_Starved")) ? StarvedBack : FCataclysmBodyTrunk::BackOverTheLine;
	}

	FChest ChestOf(const FBody& Body)
	{
		/** The way from hips to shoulders for which what is worn on the chest is as large on a level body as it was made, and how far it lies before its middle. */
		constexpr double LevelLongCm = 110.0;
		constexpr double WornAheadCm = 13.0;
		FChest Its;
		Its.Trunk = FCataclysmBodyTrunk::Between(Body.Shoulders, Body.Hips, Body.Ahead);
		Its.Middle = Its.Trunk.Shoulders;
		Its.Times = Times(Body.Shoulders[0], Body.Shoulders[1], 2.0 * HalfShouldersCm);
		if (Its.Trunk.bLevel)
		{
			// A HOUND IS NARROW between its shoulders and large all the same.
			Its.Times = FMath::Clamp(FMath::Max(Its.Times, Its.Trunk.LongCm / LevelLongCm), 0.5, 6.0);
			Its.Back = BackOf(Body);
			Its.Middle += Its.Trunk.Front * (Its.Back * Its.Trunk.LongCm - WornAheadCm * Its.Times);
		}
		else if (HangsItsHead(Body))
		{
			Its.CutAheadCm = 7.5;
		}
		return Its;
	}

	/** WHERE THE FIRST PLATE HANGS, on the chest the plates are made for: `plates()` in `tools/models/war_signs.py`. */
	const FVector FirstPlateHangs(14.82, 6.60, 41.0);
	constexpr double OnePlateTimes = 2.0;

	/** ON THE STARVED HOUND AND THE LONG ONE it hung 9 cm over the skin at the nearest and lies so much lower there: their backs fall off beside the spine. */
	double OnePlateLowerCm(const FBody& Body)
	{
		const USkeletalMeshComponent* const Skin = Cast<USkeletalMeshComponent>(Body.On);
		const USkeletalMesh* const Model = Skin ? Skin->GetSkeletalMeshAsset() : nullptr;
		const FName Name = Model ? Model->GetFName() : NAME_None;
		return Name == FName(TEXT("SK_Hound_Starved")) || Name == FName(TEXT("SK_Hound_Long")) ? 5.0 : 0.0;
	}

	const FFiles& PlatesOf(const AActor& Of)
	{
		if (Of.IsA<ACataclysmWarCreatureCharacter>() || Of.IsA<ACataclysmWarlordCharacter>())
		{
			return PlatesIron;
		}
		return Of.IsA<ACataclysmVoidlingCharacter>() || Of.IsA<ACataclysmVoidNexusCharacter>() ? PlatesShell : PlatesHide;
	}
}

TArray<FCataclysmWarSigns::FPlaced> FCataclysmWarSigns::PlacesOn(const AActor& On, const FCataclysmWarSignAsk& Ask)
{
	using namespace CataclysmWarSignFile;
	TArray<FPlaced> Made;
	if (Ask.Steps <= FMath::Max(Ask.Had, 0))
	{
		return Made;
	}
	const FBody Body = Measure(On);
	const auto Put = [&Made, &Ask](const FFiles& Files, const FTransform& Stands, const FCataclysmModelHold& Holds, double First, double Second, double Third)
	{
		FPlaced& One = Made.AddDefaulted_GetRef();
		One.Piece.Model = Files.Model;
		One.Piece.Material = Files.Material;
		One.Piece.Stands = Stands;
		One.Piece.LateSeconds = Ask.LateSeconds;
		One.Piece.Seconds = Ask.Seconds;
		One.Piece.SeeThrough = Ask.SeeThrough;
		One.Piece.Own = Ask.Own;
		One.Piece.LengthCm = static_cast<float>(First);
		One.Piece.SizeCm = static_cast<float>(Second);
		One.Piece.Bend = static_cast<float>(Third);
		One.Holds = Holds;
	};
	const auto OverTheFloor = [&On](const FTransform& Stands) { return static_cast<double>(HighOverTheFloor(On, Stands)); };
	const FChest Worn = ChestOf(Body);
	const FVector Middle = Worn.Middle;
	const FVector Spine = Worn.Trunk.Along;
	// OF ONE THAT GOES ON FOUR LEGS the back is what the camera sees, so that is its front here.
	const bool bOnFourLegs = Worn.Trunk.bLevel;
	const FVector Front = Worn.Trunk.Front;
	const double ChestTimes = Worn.Times;
	const FVector From = Ask.From ? *Ask.From : Middle + Body.Ahead * 300.0;

	switch (Ask.Sign)
	{
	case ECataclysmWarSign::Plates:
	{
		const FTransform Stands = Standing(Middle - Spine * (UnderTheShouldersCm * ChestTimes), Spine, Front, ChestTimes);
		if (Ask.Had < AllPlates)
		{
			Put(PlatesOf(On), Stands, Body.Hold(EBone::Chest), FMath::Min(Ask.Steps, AllPlates), OverTheFloor(Stands), FMath::Max(Ask.Had, 0));
		}
		break;
	}
	case ECataclysmWarSign::OnePlate:
	{
		// IT GROWS ABOUT WHERE IT HANGS, so that it hangs from the same shoulder.
		FTransform Stands = Standing(Middle - Spine * (UnderTheShouldersCm * ChestTimes), Spine, Front, ChestTimes);
		const FVector Hangs = Stands.TransformPosition(FirstPlateHangs);
		Stands.SetScale3D(FVector(ChestTimes * OnePlateTimes));
		Stands.AddToTranslation(Hangs - Stands.TransformPosition(FirstPlateHangs) - Front * (OnePlateLowerCm(Body) * ChestTimes));
		Put(PlatesOf(On), Stands, Body.Hold(EBone::Chest), 1.0, OverTheFloor(Stands), 0.0);
		break;
	}
	case ECataclysmWarSign::Earth:
		for (int32 Side = 0; Side < 2; ++Side)
		{
			// EACH LEG TURNED OUTWARD by another way, so that the two do not look alike.
			const FVector Out = Body.Ahead.RotateAngleAxis(Side ? 40.0 : -40.0, FVector::UpVector);
			const FVector Shin = (Body.Knees[Side] - Body.Feet[Side]).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
			const double ShinTimes = Times(Body.Knees[Side], Body.Feet[Side], ShinCm);
			if (Ask.Had < 2)
			{
				const FTransform Stands = Standing(Body.Feet[Side] - Shin * (AnkleCm * ShinTimes), Shin, Out, ShinTimes);
				Put(EarthShin, Stands, Body.Hold(Shins[Side]), Ask.Steps > 1 ? ToTheKnee : ToTheAnkle, OverTheFloor(Stands), Ask.Had > 0 ? ToTheAnkle : 0);
			}
			if (Ask.Steps > 2 && Ask.Had < 3)
			{
				const FVector Thigh = (Body.Hips[Side] - Body.Knees[Side]).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
				const FTransform Stands = Standing(Body.Knees[Side], Thigh, Out, Times(Body.Hips[Side], Body.Knees[Side], ThighCm));
				Put(EarthThigh, Stands, Body.Hold(Thighs[Side]), OnTheThigh, OverTheFloor(Stands), 0.0);
			}
		}
		break;
	case ECataclysmWarSign::Bolt:
	case ECataclysmWarSign::Stake:
	case ECataclysmWarSign::Spike:
	{
		// THROUGH THE FOOT THAT IS NEARER to where it comes from. NOT ON THE BONE: it is in the floor and does not follow the leg.
		const int32 Side = FVector::DistSquared2D(Body.Feet[1], From) < FVector::DistSquared2D(Body.Feet[0], From) ? 1 : 0;
		const FVector& Foot = Body.Feet[Side];
		const double IronTimes = FMath::Clamp(Times(Body.Knees[Side], Body.Feet[Side], ShinCm), 0.9, 2.0);
		const int32 Kind = static_cast<int32>(Ask.Sign) - static_cast<int32>(ECataclysmWarSign::Bolt);
		const FFiles* const Irons[] = {&IronBolt, &IronStake, &IronSpike};
		const double Leans[] = {0.1, 0.0, -0.1};
		const FVector Floor(Foot.X, Foot.Y, On.GetActorLocation().Z - On.GetSimpleCollisionHalfHeight());
		Put(*Irons[Kind], Standing(Floor, FVector::UpVector, (From - Foot).GetSafeNormal2D(UE_SMALL_NUMBER, Body.Ahead), IronTimes),
			{FCataclysmBodySlide::HangsOn(On)}, 160.0 / IronTimes, Leans[Kind], 0.0);
		Made.Last().Piece.OverTheFloorCm = 0.0f;
		Made.Last().Piece.bCastsShadow = true;
		break;
	}
	case ECataclysmWarSign::LeatherEnds:
	case ECataclysmWarSign::BannerCloth:
	{
		const bool bCloth = Ask.Sign == ECataclysmWarSign::BannerCloth;
		if (Ask.Had > 0)
		{
			break;
		}
		for (int32 Side = bCloth ? 1 : 0; Side < 2; ++Side)
		{
			const FVector Arm = (Body.Hands[Side] - Body.Elbows[Side]).GetSafeNormal(UE_SMALL_NUMBER, -FVector::UpVector);
			const double ArmTimes = Times(Body.Hands[Side], Body.Elbows[Side], ForearmCm);
			// WOUND ALONG THE ARM. An arm that hangs straight down has no upper side; its front is taken for it.
			const FTransform Stands(FRotationMatrix::MakeFromXZ(Arm, FVector::UpVector + 0.3 * Body.Ahead).ToQuat(),
									Body.Elbows[Side] + Arm * (0.1 * ForearmCm * ArmTimes), FVector(ArmTimes));
			Put(bCloth ? Cloth : Leather, Stands, Body.Hold(Forearms[Side]), 1.0, OverTheFloor(Stands), bCloth ? 0.35 : 0.0);
		}
		break;
	}
	case ECataclysmWarSign::OpenCut:
	{
		// NEVER ON THE BELLY of one that goes on four legs, however low the blow came from: the camera would not see it.
		const FVector Side = !bOnFourLegs && ((From - Middle) | Front) < 0.0 ? -Front : Front;
		const double Longs[] = {0.4, 0.67, 1.0, 1.0, 0.8};
		const int32 Step = FMath::Clamp(Ask.Steps, 1, static_cast<int32>(UE_ARRAY_COUNT(Longs)));
		const FVector Across = Spine ^ Side;
		const FVector Here = Middle - Spine * (20.0 * ChestTimes) + Side * (Worn.CutAheadCm * ChestTimes) + Across * (Step <= 3 ? 3.0 * ChestTimes : 0.0);
		// ALONG THE CHEST, LEVEL ACROSS IT, OR TWO THAT CROSS.
		if (Step == CrossedCuts)
		{
			for (const double Leans : {-1.0, 1.0})
			{
				Put(Cut, Standing(Here, (Spine + Across * Leans).GetSafeNormal(), Side, ChestTimes), Body.Hold(EBone::Chest), Longs[Step - 1], 0.0, 0.0);
			}
			break;
		}
		Put(Cut, Standing(Here, Step == LevelCut ? Across : Spine, Side, ChestTimes), Body.Hold(EBone::Chest), Longs[Step - 1], 0.0, 0.0);
		break;
	}
	case ECataclysmWarSign::RoundShield:
	{
		if (const TOptional<FCataclysmWarPaint::FHeldShield> Real = FCataclysmWarPaint::RealShieldOf(On))
		{
			// THE CLOTH IS WOUND ROUND THE EDGE THAT IS LOWEST NOW, along it, so that its ends hang free.
			const bool bAcross = FMath::Abs(Real->Across.GetSafeNormal().Z) > FMath::Abs(Real->Up.GetSafeNormal().Z);
			const FVector Down = bAcross ? Real->Across * -FMath::Sign(Real->Across.Z) : Real->Up * (Real->Up.Z > 0.0 ? -1.0 : 1.0);
			const FVector Along = (bAcross ? Real->Up : Real->Across).GetSafeNormal(UE_SMALL_NUMBER, Body.Right);
			const FTransform Stands(FRotationMatrix::MakeFromXZ(Along, -Down).ToQuat(), Real->Middle + 0.85 * Down - Along * (0.5 * ForearmCm), FVector::OneVector);
			Put(Cloth, Stands, {Real->On}, 1.0, OverTheFloor(Stands), 0.35);
			break;
		}
		const FTransform Stands = RoundShieldOn(On, Body);
		Put(RoundShield, Stands, Body.Hold(Forearms[0]), 1.0, OverTheFloor(Stands), 0.35);
		break;
	}
	case ECataclysmWarSign::StuckSword:
	{
		const auto Thigh = [&Body](int32 Side) { return 0.5 * (Body.Hips[Side] + Body.Knees[Side]); };
		const int32 Side = FVector::DistSquared2D(Thigh(1), From) < FVector::DistSquared2D(Thigh(0), From) ? 1 : 0;
		// ITS POINT GOES AWAY FROM THE THROWER AND DOWN, and comes out behind: most of the blade is still in front, so that the camera sees the hilt.
		const FVector Into = ((Thigh(Side) - From).GetSafeNormal2D(UE_SMALL_NUMBER, -Body.Ahead) - 0.55 * FVector::UpVector).GetSafeNormal();
		const double SwordTimes = FMath::Clamp(Times(Body.Hips[Side], Body.Knees[Side], ThighCm), 0.9, 1.6);
		const FTransform Stands(FRotationMatrix::MakeFromXZ(Into, FVector::UpVector).ToQuat(), Thigh(Side) - Into * (12.0 * SwordTimes), FVector(SwordTimes));
		Put(StuckSword, Stands, Body.Hold(Thighs[Side]), 0.0, OverTheFloor(Stands), 0.0);
		break;
	}
	default:
		break;
	}
	for (FPlaced& One : Made)
	{
		// WHAT FALLS OFF LIES WHERE IT FELL and does not go on with the body.
		One.Holds.bStaysWhereItEnds = true;
		One.Holds.ClosingSeconds = ClosingSecondsOf(Ask.Sign);
	}
	return Made;
}

FCataclysmWarSigns::FPlace FCataclysmWarSigns::PlaceOf(const AActor& On, EPart Part)
{
	using namespace CataclysmWarSignFile;
	const FBody Body = Measure(On);
	FPlace Place;
	FCataclysmModelHold Holds;
	if (Part == EPart::Chest)
	{
		const FChest Worn = ChestOf(Body);
		const FCataclysmBodyTrunk& Trunk = Worn.Trunk;
		Place.Stands = Standing(Trunk.Shoulders - Trunk.Along * (UnderTheShouldersCm * Worn.Times), Trunk.Along, Trunk.Front, Worn.Times);
		if (Trunk.bLevel)
		{
			// ROUND A TRUNK THAT IS HIGHER THAN WIDE, and not round a man's.
			constexpr double RoundAheadCm = 17.0;
			Place.Stands.SetScale3D(FVector(Worn.Back * Trunk.LongCm / RoundAheadCm,
											FMath::Max(Trunk.HalfWideCm, Trunk.SideOfTheLine * Trunk.LongCm) / HalfShouldersCm, Worn.Times));
		}
		Holds = Body.Hold(EBone::Chest);
	}
	else if (Part == EPart::Feet)
	{
		// ACROSS THE TWO FEET AS THEY STAND NOW, one of which may be far ahead.
		const FVector Across = (Body.Feet[1] - Body.Feet[0]).GetSafeNormal2D(UE_SMALL_NUMBER, Body.Right);
		const FVector Between = 0.5 * (Body.Feet[0] + Body.Feet[1]);
		const FVector Floor(Between.X, Between.Y, On.GetActorLocation().Z - On.GetSimpleCollisionHalfHeight());
		Place.Stands = Standing(Floor, FVector::UpVector, FVector::UpVector ^ -Across, FMath::Clamp(Times(Body.Knees[0], Body.Feet[0], ShinCm), 0.8, 2.5));
		Holds.On = FCataclysmBodySlide::HangsOn(On);
	}
	else
	{
		const int32 Side = Part == EPart::RightForearm ? 1 : 0;
		const FVector Arm = (Body.Hands[Side] - Body.Elbows[Side]).GetSafeNormal(UE_SMALL_NUMBER, -FVector::UpVector);
		const double ArmTimes = Times(Body.Hands[Side], Body.Elbows[Side], ForearmCm);
		Place.Stands = FTransform(FRotationMatrix::MakeFromXZ(Arm, FVector::UpVector + 0.3 * Body.Ahead).ToQuat(),
								  Body.Elbows[Side] + Arm * (0.1 * ForearmCm * ArmTimes), FVector(ArmTimes));
		Holds = Body.Hold(Forearms[Side]);
	}
	Place.On = Holds.On;
	Place.Bone = Holds.Bone;
	Place.HighCm = HighOverTheFloor(On, Place.Stands);
	return Place;
}

FCataclysmWarSigns::FRim FCataclysmWarSigns::RimOfTheStance(const AActor& Bearer, float Round)
{
	using namespace CataclysmWarSignFile;
	double Sine = 0.0;
	double Cosine = 1.0;
	FMath::SinCos(&Sine, &Cosine, UE_DOUBLE_TWO_PI * Round);
	FRim Rim;
	FVector Off;
	if (const TOptional<FCataclysmWarPaint::FHeldShield> Real = FCataclysmWarPaint::RealShieldOf(Bearer))
	{
		Rim.On = Real->On;
		Off = Real->Across * Cosine + Real->Up * Sine;
		Rim.At = Real->Middle + Off;
	}
	else
	{
		const FBody Body = Measure(Bearer);
		const FTransform Stands = RoundShieldOn(Bearer, Body);
		const FCataclysmModelHold Hold = Body.Hold(Forearms[0]);
		Rim.On = Hold.On;
		Rim.Bone = Hold.Bone;
		Off = Stands.TransformVector(FVector(0.0, Cosine, Sine) * RoundShieldRadiusCm);
		Rim.At = Stands.TransformPosition(FVector(RoundShieldAheadCm, 0.0, 0.0)) + Off;
	}
	Rim.Out = Off.GetSafeNormal(UE_SMALL_NUMBER, Bearer.GetActorForwardVector());
	return Rim;
}

TArray<ACataclysmModelLook*> FCataclysmWarSigns::Show(const AActor& User, const AActor& On, const FCataclysmWarSignAsk& Ask)
{
	TArray<ACataclysmModelLook*> Shown;
	for (const FPlaced& One : PlacesOn(On, Ask))
	{
		if (ACataclysmModelLook* Look = ACataclysmModelLook::Show(User, MakeArrayView(&One.Piece, 1), One.Holds))
		{
			Shown.Add(Look);
		}
	}
	return Shown;
}

TArray<FString> FCataclysmWarSigns::FilesOf(TConstArrayView<ECataclysmWarSign> Signs)
{
	using namespace CataclysmWarSignFile;
	TArray<FString> Files;
	const auto Add = [&Files](std::initializer_list<FFiles> Those)
	{
		for (const FFiles& One : Those)
		{
			Files.AddUnique(One.Model);
			Files.AddUnique(One.Material);
		}
	};
	for (const ECataclysmWarSign Sign : Signs)
	{
		switch (Sign)
		{
		case ECataclysmWarSign::Plates:
		case ECataclysmWarSign::OnePlate: Add({PlatesIron, PlatesHide, PlatesShell}); break;
		case ECataclysmWarSign::Earth: Add({EarthShin, EarthThigh}); break;
		case ECataclysmWarSign::Bolt: Add({IronBolt}); break;
		case ECataclysmWarSign::Stake: Add({IronStake}); break;
		case ECataclysmWarSign::Spike: Add({IronSpike}); break;
		case ECataclysmWarSign::LeatherEnds: Add({Leather}); break;
		case ECataclysmWarSign::BannerCloth: Add({Cloth}); break;
		case ECataclysmWarSign::OpenCut: Add({Cut}); break;
		case ECataclysmWarSign::RoundShield: Add({RoundShield, Cloth}); break;
		case ECataclysmWarSign::StuckSword: Add({StuckSword}); break;
		default: break;
		}
	}
	return Files;
}
