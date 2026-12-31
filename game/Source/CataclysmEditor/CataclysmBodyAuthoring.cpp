// Copyright Stephen Dubois. All Rights Reserved.

#include "CataclysmBodyAuthoring.h"

#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimSequence.h"
#include "Animation/MorphTarget.h"
#include "AnimationRuntime.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Character/CataclysmPlayerBodies.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/SkinnedAssetCommon.h"
#include "IAssetTools.h"
#include "Items/CataclysmWeaponMeshes.h"
#include "Misc/PackageName.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "UObject/Package.h"

namespace CataclysmGrip
{
	const TCHAR* const Fingers[] = {TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb")};
	constexpr int32 FingerCount = UE_ARRAY_COUNT(Fingers);
	constexpr int32 Thumb = 4;
	constexpr int32 JointCount = 3;
	/** How far a joint may close, in degrees, from the root outwards: a finger's three and the thumb's three. */
	const int32 FingerLimits[JointCount] = {90, 110, 80};
	const int32 ThumbLimits[JointCount] = {60, 60, 80};
	/** Skin this near the shaft touches it, and the thumb's skin this near a finger's lies on it, in cm. */
	constexpr double TouchCm = 0.05;
	constexpr double OnAFingerCm = 0.45;
	/** By how much a joint is turned to find which way it closes, in degrees, and what a turn must bring the fingertip nearer to count, in cm. */
	constexpr double ProbeDegrees = 15.0;
	constexpr double ProbeGainCm = 0.05;

	/** A point of the skin that a finger's bones move. */
	struct FPoint
	{
		FVector Rest = FVector::ZeroVector;
		FVector Now = FVector::ZeroVector;
		TArray<TPair<int32, float>, TInlineAllocator<8>> Shares;
		int32 Finger = INDEX_NONE;
		/** The joint of its finger that moves it most: 0 at the root, 2 at the tip. */
		int32 Joint = 0;
	};

	/** One hand being closed: the mesh's bones as they lie, and the shaft. */
	struct FHand
	{
		const FReferenceSkeleton* Bones = nullptr;
		TArray<FTransform> AtRest;
		TArray<FTransform> Local;
		TArray<FPoint> Points;
		int32 Joints[FingerCount][JointCount];
		FVector ShaftAt = FVector::ZeroVector;
		FVector ShaftAlong = FVector::UpVector;
		double Radius = 0.0;

		/** Lays the skin of `Finger` where the bones' turns in `Local` put it. */
		void Skin(const int32 Finger)
		{
			TArray<FTransform> Placed;
			FAnimationRuntime::FillUpComponentSpaceTransforms(*Bones, Local, Placed);
			for (FPoint& Point : Points)
			{
				if (Point.Finger != Finger)
				{
					continue;
				}
				FVector Sum = FVector::ZeroVector;
				for (const TPair<int32, float>& Share : Point.Shares)
				{
					Sum += Placed[Share.Key].TransformPosition(AtRest[Share.Key].InverseTransformPosition(Point.Rest)) * Share.Value;
				}
				Point.Now = Sum;
			}
		}

		double FromTheShaft(const FVector& Where) const
		{
			return FMath::PointDistToLine(Where, ShaftAlong, ShaftAt) - Radius;
		}

		/** How far the pad of `Finger` lies from the shaft: the nearest of the skin its last joint moves. Below nought it is inside. */
		double Pad(const int32 Finger) const
		{
			double Nearest = UE_BIG_NUMBER;
			for (const FPoint& Point : Points)
			{
				if (Point.Finger == Finger && Point.Joint == JointCount - 1)
				{
					Nearest = FMath::Min(Nearest, FromTheShaft(Point.Now));
				}
			}
			return Nearest;
		}

		/** The fingertip's mean distance from the shaft, which a joint's closing makes smaller. */
		double TipFromTheShaft(const int32 Finger) const
		{
			double Sum = 0.0;
			int32 Count = 0;
			for (const FPoint& Point : Points)
			{
				if (Point.Finger == Finger && Point.Joint == JointCount - 1)
				{
					Sum += FromTheShaft(Point.Now);
					++Count;
				}
			}
			return Count ? Sum / Count : UE_BIG_NUMBER;
		}

		/** Whether the skin that `Joint` of `Finger` moves lies on the shaft, or the thumb's on a finger. */
		bool Touches(const int32 Finger, const int32 Joint) const
		{
			for (const FPoint& Point : Points)
			{
				if (Point.Finger != Finger || Point.Joint < Joint)
				{
					continue;
				}
				if (FromTheShaft(Point.Now) <= TouchCm)
				{
					return true;
				}
				if (Finger == Thumb)
				{
					for (const FPoint& Other : Points)
					{
						if (Other.Finger != Thumb && FVector::DistSquared(Other.Now, Point.Now) < OnAFingerCm * OnAFingerCm)
						{
							return true;
						}
					}
				}
			}
			return false;
		}

		/** The bone's own axis about which `Joint` of `Finger` closes: the turn that brings the fingertip nearest the shaft. Zero when none does. */
		FVector Closes(const int32 Finger, const int32 Joint)
		{
			const int32 Bone = Joints[Finger][Joint];
			const FQuat Was = Local[Bone].GetRotation();
			Skin(Finger);
			const double Before = TipFromTheShaft(Finger);
			FVector Best = FVector::ZeroVector;
			double Nearest = Before - ProbeGainCm;
			for (const FVector& Axis : {FVector::XAxisVector, -FVector::XAxisVector, FVector::YAxisVector, -FVector::YAxisVector, FVector::ZAxisVector, -FVector::ZAxisVector})
			{
				Local[Bone].SetRotation(Was * FQuat(Axis, FMath::DegreesToRadians(ProbeDegrees)));
				Skin(Finger);
				const double After = TipFromTheShaft(Finger);
				if (After < Nearest)
				{
					Nearest = After;
					Best = Axis;
				}
			}
			Local[Bone].SetRotation(Was);
			Skin(Finger);
			return Best;
		}

		/** Closes `Finger` joint by joint and says how far each went, in degrees. */
		void Close(const int32 Finger, int32 OutDegrees[JointCount])
		{
			FVector Axis = FVector::ZeroVector;
			for (int32 Joint = 0; Joint < JointCount; ++Joint)
			{
				OutDegrees[Joint] = 0;
				// A JOINT FURTHER OUT CLOSES AS THE ONE BEFORE IT when no turn of its own brings the tip nearer: it lies round the shaft already.
				const FVector Own = Closes(Finger, Joint);
				Axis = Own.IsZero() ? Axis : Own;
				if (Axis.IsZero())
				{
					continue;
				}
				const int32 Bone = Joints[Finger][Joint];
				const FQuat Was = Local[Bone].GetRotation();
				const int32 Limit = (Finger == Thumb ? ThumbLimits : FingerLimits)[Joint];
				while (OutDegrees[Joint] < Limit && !Touches(Finger, Joint))
				{
					++OutDegrees[Joint];
					Local[Bone].SetRotation(Was * FQuat(Axis, FMath::DegreesToRadians(static_cast<double>(OutDegrees[Joint]))));
					Skin(Finger);
				}
			}
		}
	};
}

bool UCataclysmBodyAuthoring::SetScreenSizes(USkeletalMesh* Mesh, const TArray<float>& Sizes)
{
	if (!Mesh || Mesh->GetLODNum() != Sizes.Num())
	{
		return false;
	}
	Mesh->Modify();
	for (int32 Level = 0; Level < Sizes.Num(); ++Level)
	{
		Mesh->GetLODInfo(Level)->ScreenSize = FPerPlatformFloat(Sizes[Level]);
	}
	Mesh->MarkPackageDirty();
	return true;
}

FString UCataclysmBodyAuthoring::RestPoseAgainst(const USkeletalMesh* Mesh, const USkeletalMesh* Like, float& OutFarthestCm, float& OutFingersCm, int32& OutMissing)
{
	OutFarthestCm = OutFingersCm = 0.0f;
	OutMissing = 0;
	if (!Mesh || !Like)
	{
		return FString();
	}
	const CataclysmPlayerBodies::FRestPose Rest = CataclysmPlayerBodies::RestPoseAgainst(*Mesh, *Like);
	OutFarthestCm = Rest.FarthestCm;
	OutFingersCm = Rest.FingersCm;
	OutMissing = Rest.Missing;
	return FString::Printf(TEXT("%d bones, %d not the other's; farthest %s %.4f cm; fingers %s %.3f cm; most turned %s %.3f degrees"), Rest.Bones, Rest.Missing,
						   *Rest.Farthest.ToString(), Rest.FarthestCm, *Rest.FarthestFinger.ToString(), Rest.FingersCm, *Rest.MostTurned.ToString(), Rest.MostTurnedDegrees);
}

TArray<int32> UCataclysmBodyAuthoring::MorphTargetPoints(const USkeletalMesh* Mesh, FName MorphTarget)
{
	TArray<int32> Points;
	if (const UMorphTarget* const Morph = Mesh ? Mesh->FindMorphTarget(MorphTarget) : nullptr)
	{
		for (int32 Level = 0; Level < Mesh->GetLODNum(); ++Level)
		{
			int32 Moved = 0;
			for (FMorphTargetDeltaIterator Delta = Morph->GetDeltaIteratorForLOD(Level); !Delta.AtEnd(); ++Delta)
			{
				++Moved;
			}
			Points.Add(Moved);
		}
	}
	return Points;
}

bool UCataclysmBodyAuthoring::CopyPackages(const TMap<FString, FString>& FromTo)
{
	return !FromTo.IsEmpty() && IAssetTools::Get().AdvancedCopyPackages(FromTo, /*bForceAutosave=*/true, /*bCopyOverAllDestinationOverlaps=*/true);
}

UAnimSequence* UCataclysmBodyAuthoring::MakeTheGrip(USkeletalMesh* Mesh, const FString& PackagePath, float ShaftRadiusCm, FString& OutSaid)
{
	using namespace CataclysmGrip;

	OutSaid.Reset();
	const FSkeletalMeshRenderData* const Render = Mesh ? Mesh->GetResourceForRendering() : nullptr;
	if (!Render || Render->LODRenderData.IsEmpty() || !Mesh->GetSkeleton() || ShaftRadiusCm <= 0.0f)
	{
		OutSaid = TEXT("no mesh with a skeleton and a skin was given, or no shaft");
		return nullptr;
	}
	const FSkeletalMeshLODRenderData& Level = Render->LODRenderData[0];
	const FSkinWeightVertexBuffer& Weights = Level.SkinWeightVertexBuffer;
	const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
	TMap<FName, FQuat> Turned;
	const TCHAR Sides[] = {TEXT('r'), TEXT('l')};
	for (int32 Side = 0; Side < 2; ++Side)
	{
		const FName SocketName = Side == 0 ? UCataclysmWeaponMeshes::RightHandSocket : UCataclysmWeaponMeshes::LeftHandSocket;
		const USkeletalMeshSocket* const Socket = Mesh->FindSocket(SocketName);
		const int32 HandBone = Socket ? Bones.FindBoneIndex(Socket->BoneName) : INDEX_NONE;
		if (HandBone == INDEX_NONE)
		{
			OutSaid = FString::Printf(TEXT("the mesh has no socket %s on a bone of its own"), *SocketName.ToString());
			return nullptr;
		}
		FHand Hand;
		Hand.Bones = &Bones;
		Hand.Local = Bones.GetRefBonePose();
		FAnimationRuntime::FillUpComponentSpaceTransforms(Bones, Hand.Local, Hand.AtRest);
		const FTransform Grip = Socket->GetSocketLocalTransform() * Hand.AtRest[HandBone];
		Hand.ShaftAt = Grip.GetLocation();
		Hand.ShaftAlong = Grip.GetUnitAxis(EAxis::Z);
		Hand.Radius = ShaftRadiusCm;
		TMap<int32, TPair<int32, int32>> JointOf;
		for (int32 Finger = 0; Finger < FingerCount; ++Finger)
		{
			for (int32 Joint = 0; Joint < JointCount; ++Joint)
			{
				const FString Name = FString::Printf(TEXT("%s_0%d_%c"), Fingers[Finger], Joint + 1, Sides[Side]);
				Hand.Joints[Finger][Joint] = Bones.FindBoneIndex(FName(*Name));
				if (Hand.Joints[Finger][Joint] == INDEX_NONE)
				{
					OutSaid = FString::Printf(TEXT("the mesh has no bone %s"), *Name);
					return nullptr;
				}
				JointOf.Add(Hand.Joints[Finger][Joint], TPair<int32, int32>(Finger, Joint));
			}
		}
		for (uint32 Vertex = 0; Vertex < Level.GetNumVertices(); ++Vertex)
		{
			int32 Section = 0;
			int32 InSection = 0;
			Level.GetSectionFromVertexIndex(static_cast<int32>(Vertex), Section, InSection);
			const TArray<FBoneIndexType>& Map = Level.RenderSections[Section].BoneMap;
			FPoint Point;
			float Most = 0.0f;
			for (uint32 Influence = 0; Influence < Weights.GetMaxBoneInfluences(); ++Influence)
			{
				const float Share = static_cast<float>(Weights.GetBoneWeight(Vertex, Influence)) / 65535.0f;
				const int32 InMap = static_cast<int32>(Weights.GetBoneIndex(Vertex, Influence));
				if (Share <= 0.0f || !Map.IsValidIndex(InMap))
				{
					continue;
				}
				Point.Shares.Add(TPair<int32, float>(static_cast<int32>(Map[InMap]), Share));
				const TPair<int32, int32>* const Moves = JointOf.Find(static_cast<int32>(Map[InMap]));
				if (Moves && Share > Most)
				{
					Most = Share;
					Point.Finger = Moves->Key;
					Point.Joint = Moves->Value;
				}
			}
			// THE SKIN A FINGER MOVES BY HALF OR MORE: what lies between it and the palm is the palm's.
			if (Most >= 0.5f)
			{
				Point.Rest = Point.Now = FVector(Level.StaticVertexBuffers.PositionVertexBuffer.VertexPosition(Vertex));
				Hand.Points.Add(MoveTemp(Point));
			}
		}
		OutSaid += FString::Printf(TEXT("%s%c:"), Side == 0 ? TEXT("") : TEXT(" | "), Sides[Side]);
		double Deepest = 0.0;
		for (int32 Finger = 0; Finger < FingerCount; ++Finger)
		{
			if (!Hand.Points.ContainsByPredicate([Finger](const FPoint& Point) { return Point.Finger == Finger && Point.Joint == JointCount - 1; }))
			{
				OutSaid = FString::Printf(TEXT("no skin of the mesh is moved by the last bone of the %s finger of the hand %c"), Fingers[Finger], Sides[Side]);
				return nullptr;
			}
			int32 Degrees[JointCount];
			Hand.Close(Finger, Degrees);
			OutSaid += FString::Printf(TEXT(" %s %d/%d/%d pad %.2f"), Fingers[Finger], Degrees[0], Degrees[1], Degrees[2], Hand.Pad(Finger));
			for (int32 Joint = 0; Joint < JointCount; ++Joint)
			{
				Turned.Add(Bones.GetBoneName(Hand.Joints[Finger][Joint]), Hand.Local[Hand.Joints[Finger][Joint]].GetRotation());
			}
		}
		for (const FPoint& Point : Hand.Points)
		{
			Deepest = FMath::Min(Deepest, Hand.FromTheShaft(Point.Now));
		}
		OutSaid += FString::Printf(TEXT(" deepest %.2f, %d points"), -Deepest, Hand.Points.Num());
	}

	UPackage* const Package = CreatePackage(*PackagePath);
	UAnimSequence* const Clip = NewObject<UAnimSequence>(Package, *FPackageName::GetShortName(PackagePath), RF_Public | RF_Standalone | RF_Transactional);
	Clip->SetSkeleton(Mesh->GetSkeleton());
	IAnimationDataController& Controller = Clip->GetController();
	Controller.InitializeModel();
	Controller.OpenBracket(FText::FromString(TEXT("The grip")), /*bShouldTransact=*/false);
	Controller.SetFrameRate(FFrameRate(30, 1), false);
	Controller.SetNumberOfFrames(FFrameNumber(1), false);
	for (const TPair<FName, FQuat>& Bone : Turned)
	{
		// THE BONE STAYS WHERE THIS MESH HAS IT: a body's fingers are its own length.
		const FTransform& AtRest = Bones.GetRefBonePose()[Bones.FindBoneIndex(Bone.Key)];
		Controller.AddBoneCurve(Bone.Key, false);
		Controller.SetBoneTrackKeys(Bone.Key, TArray<FVector>{AtRest.GetLocation(), AtRest.GetLocation()}, TArray<FQuat>{Bone.Value, Bone.Value},
									TArray<FVector>{FVector::OneVector, FVector::OneVector}, false);
	}
	Controller.NotifyPopulated();
	Controller.CloseBracket(false);
	FAssetRegistryModule::AssetCreated(Clip);
	Package->MarkPackageDirty();
	return Clip;
}
