// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodyParts.h"

#include "Character/CataclysmCharacterBase.h"
#include "Chaos/GeometryQueries.h"
#include "Chaos/ImplicitObject.h"
#include "Chaos/ShapeInstance.h"
#include "Chaos/Sphere.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Physics/Experimental/ChaosInterfaceUtils.h"
#include "Physics/PhysicsInterfaceTypes.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

static TAutoConsoleVariable<int32> CVarBodyPartsInTheScene(
	TEXT("Cataclysm.BodyPartsInTheScene"), 0,
	TEXT("0: a search asks a character's body parts itself. 1: the parts are bodies in the physics scene, as they were ")
	TEXT("before, for every character that begins play from now on. For one measuring run of issue #3032."),
	ECVF_Default);

/** One part: the shapes one bone carries, made at the size the bone had. */
struct FCataclysmBodyShapes::FPart
{
	TWeakObjectPtr<USkeletalBodySetup> Setup;
	int32 Bone = INDEX_NONE;
	/** Its place in the physics asset's list, which is what the engine calls a body of a model by. */
	int32 Index = INDEX_NONE;

	TArray<Chaos::FImplicitObjectPtr> Shapes;
	FVector MadeAtScale = FVector::ZeroVector;
	bool bMade = false;
	/** The farthest any of its shapes is from the bone, in cm at the size it was made. */
	double RadiusCm = 0.0;

	/** As `UBodySetup::AddShapesToRigidActor_AssumesLocked` makes them for a body in the scene. */
	void Make(const FVector& Scale)
	{
		Shapes.Reset();
		RadiusCm = 0.0;
		MadeAtScale = Scale;
		bMade = true;
		USkeletalBodySetup* Its = Setup.Get();
		if (!Its)
		{
			return;
		}
		// A CONVEX SHAPE HAS NO GEOMETRY UNTIL THIS IS ASKED. It does nothing when it is there already.
		Its->CreatePhysicsMeshes();

		FGeometryAddParams Params;
		Params.bDoubleSided = Its->bDoubleSidedGeometry;
		Params.CollisionData.CollisionFlags.bEnableQueryCollision = true;
		Params.CollisionTraceType = Its->GetCollisionTraceFlag();
		// THE ENGINE'S OWN SMALLEST SIZE, for a bone shrunk to nothing.
		Params.Scale = Scale.IsNearlyZero() ? FVector(0.1) : Scale;
		Params.SimpleMaterial = nullptr;
		Params.LocalTransform = FTransform::Identity;
		Params.WorldTransform = FTransform::Identity;
		Params.Geometry = &Its->AggGeom;
		Params.TriMeshGeometries = MakeArrayView(Its->TriMeshGeometries);

		TArray<Chaos::FImplicitObjectPtr> Made;
		Chaos::FShapesArray Settings;
		ChaosInterface::CreateGeometry(Params, Made, Settings);
		for (int32 Each = 0; Each < Made.Num(); ++Each)
		{
			// A SHAPE THE ASSET KEEPS OUT OF SEARCHES STAYS OUT.
			if (!Made[Each] || !Settings.IsValidIndex(Each) || !Settings[Each]->GetQueryEnabled())
			{
				continue;
			}
			const Chaos::FAABB3 Box = Made[Each]->BoundingBox();
			const FVector Farthest(FMath::Max(FMath::Abs(Box.Min().X), FMath::Abs(Box.Max().X)),
								   FMath::Max(FMath::Abs(Box.Min().Y), FMath::Abs(Box.Max().Y)),
								   FMath::Max(FMath::Abs(Box.Min().Z), FMath::Abs(Box.Max().Z)));
			RadiusCm = FMath::Max(RadiusCm, Farthest.Size());
			Shapes.Add(Made[Each]);
		}
	}
};

FCataclysmBodyShapes::FCataclysmBodyShapes() = default;
FCataclysmBodyShapes::~FCataclysmBodyShapes() = default;

namespace
{
	/** Added to every quick refusal, so that rounding never refuses what the exact test would find. In cm. */
	constexpr double BodyPartRoundingCm = 0.1;

	/** The size the engine gives a body: the bone's, or the whole model's when that is stretched unevenly. */
	FVector SizeOfBodyPart(const FTransform& BoneInWorld, const FVector& ModelScale)
	{
		return ModelScale.IsUniform() ? BoneInWorld.GetScale3D() : ModelScale;
	}
}

void FCataclysmBodyShapes::BringUpToDate(const USkeletalMeshComponent& Body)
{
	const UPhysicsAsset* Asset = Body.GetPhysicsAsset();
	const USkeletalMesh* Model = Body.GetSkeletalMeshAsset();
	if (MadeFrom != FObjectKey(Asset) || MadeForModel != FObjectKey(Model))
	{
		MadeFrom = FObjectKey(Asset);
		MadeForModel = FObjectKey(Model);
		bReachKnown = false;
		Parts.Reset();
		const int32 Count = Asset && Model ? Asset->SkeletalBodySetups.Num() : 0;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			USkeletalBodySetup* Setup = Asset->SkeletalBodySetups[Index];
			// A BODY THE ASSET MARKS AS COLLIDING WITH NOTHING was found by no search either (`BuildBodyFilterData`).
			if (!Setup || Setup->CollisionReponse == EBodyCollisionResponse::BodyCollision_Disabled)
			{
				continue;
			}
			const int32 Bone = Body.GetBoneIndex(Setup->BoneName);
			if (Bone != INDEX_NONE)
			{
				FPart& Part = Parts.AddDefaulted_GetRef();
				Part.Setup = Setup;
				Part.Bone = Bone;
				Part.Index = Index;
			}
		}
	}

	// A NEW POSE IS WRITTEN INTO THE OTHER OF TWO BUFFERS, so the buffer's address tells it apart too, also between two
	// poses of one frame, which the engine gives the same number. `ForgetTheReach` comes only after a clip's notifies.
	const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
	const FVector Scale = Body.GetComponentScale();
	const uint32 Pose = Body.GetBoneTransformRevisionNumber();
	if (bReachKnown && KnownOnFrame == GFrameCounter && KnownForPose == Pose && KnownForBones == Bones.GetData()
		&& KnownForScale == Scale)
	{
		return;
	}
	bReachKnown = true;
	KnownOnFrame = GFrameCounter;
	KnownForPose = Pose;
	KnownForBones = Bones.GetData();
	KnownForScale = Scale;

	ReachCm = 0.0;
	const FTransform& InWorld = Body.GetComponentTransform();
	for (FPart& Part : Parts)
	{
		if (!Bones.IsValidIndex(Part.Bone))
		{
			continue;
		}
		const FTransform Bone = Bones[Part.Bone] * InWorld;
		const FVector Size = SizeOfBodyPart(Bone, Scale);
		if (!Part.bMade || !Part.MadeAtScale.Equals(Size))
		{
			Part.Make(Size);
		}
		if (!Part.Shapes.IsEmpty())
		{
			ReachCm = FMath::Max(ReachCm, FVector::Dist(Bone.GetLocation(), InWorld.GetLocation()) + Part.RadiusCm);
		}
	}
}

bool FCataclysmBodyShapes::MayReach(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm)
{
	if (!Body.IsRegistered())
	{
		return false;
	}
	BringUpToDate(Body);
	return ReachCm > 0.0
		&& FVector::DistSquared(Body.GetComponentLocation(), Centre)
			   <= FMath::Square(ReachCm + RadiusCm + BodyPartRoundingCm);
}

bool FCataclysmBodyShapes::TouchedBySphere(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm,
										   TArray<int32>* OutParts)
{
	if (RadiusCm <= 0.0f || !MayReach(Body, Centre, RadiusCm))
	{
		return false;
	}
	const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
	const FTransform& InWorld = Body.GetComponentTransform();
	const Chaos::FSphere Sphere(Chaos::FVec3(0.0), RadiusCm);
	const Chaos::FRigidTransform3 SphereAt(Centre, FQuat::Identity);
	bool bTouched = false;
	for (const FPart& Part : Parts)
	{
		if (Part.Shapes.IsEmpty() || !Bones.IsValidIndex(Part.Bone))
		{
			continue;
		}
		const FTransform Bone = Bones[Part.Bone] * InWorld;
		if (FVector::DistSquared(Bone.GetLocation(), Centre)
			> FMath::Square(Part.RadiusCm + RadiusCm + BodyPartRoundingCm))
		{
			continue;
		}
		const Chaos::FRigidTransform3 PartAt(Bone.GetLocation(), Bone.GetRotation());
		for (const Chaos::FImplicitObjectPtr& Shape : Part.Shapes)
		{
			if (Chaos::OverlapQuery(*Shape, PartAt, Sphere, SphereAt, /*Thickness=*/0))
			{
				bTouched = true;
				if (OutParts)
				{
					OutParts->Add(Part.Index);
				}
				break;
			}
		}
		if (bTouched && !OutParts)
		{
			return true;
		}
	}
	return bTouched;
}

bool FCataclysmBodyShapes::MetByRay(const USkeletalMeshComponent& Body, const FVector& From, const FVector& To,
									float& OutDistanceCm, FVector& OutPoint, int32& OutPart)
{
	const FVector Direction = (To - From).GetSafeNormal();
	double LengthCm = FVector::Dist(From, To);
	if (Direction.IsZero() || !MayReach(Body, FMath::ClosestPointOnSegment(Body.GetComponentLocation(), From, To), 0.0f))
	{
		return false;
	}
	const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
	const FTransform& InWorld = Body.GetComponentTransform();
	bool bMet = false;
	for (const FPart& Part : Parts)
	{
		if (Part.Shapes.IsEmpty() || !Bones.IsValidIndex(Part.Bone))
		{
			continue;
		}
		const FTransform Bone = Bones[Part.Bone] * InWorld;
		if (FMath::PointDistToSegmentSquared(Bone.GetLocation(), From, To)
			> FMath::Square(Part.RadiusCm + BodyPartRoundingCm))
		{
			continue;
		}
		const Chaos::FRigidTransform3 PartAt(Bone.GetLocation(), Bone.GetRotation());
		const Chaos::FVec3 LocalFrom = PartAt.InverseTransformPositionNoScale(From);
		const Chaos::FVec3 LocalDirection = PartAt.InverseTransformVectorNoScale(Direction);
		for (const Chaos::FImplicitObjectPtr& Shape : Part.Shapes)
		{
			Chaos::FReal DistanceCm = 0.0;
			Chaos::FVec3 Point, Normal;
			int32 Face = INDEX_NONE;
			if (Shape->Raycast(LocalFrom, LocalDirection, LengthCm, /*Thickness=*/0.0, DistanceCm, Point, Normal, Face)
				&& (!bMet || DistanceCm < LengthCm))
			{
				bMet = true;
				LengthCm = DistanceCm;
				OutDistanceCm = static_cast<float>(DistanceCm);
				OutPoint = From + Direction * DistanceCm;
				OutPart = Part.Index;
			}
		}
	}
	return bMet;
}

UCataclysmBodyParts* UCataclysmBodyParts::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmBodyParts>() : nullptr;
}

bool UCataclysmBodyParts::AreInTheScene()
{
	return CVarBodyPartsInTheScene.GetValueOnGameThread() != 0;
}

void UCataclysmBodyParts::Deinitialize()
{
	SignedIn.Reset();
	Super::Deinitialize();
}

void UCataclysmBodyParts::SignIn(ACataclysmCharacterBase* Character)
{
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body || ShapesOf(Character))
	{
		return;
	}
	FSignedIn& Entry = SignedIn.AddDefaulted_GetRef();
	Entry.Character = Character;
	Entry.Shapes = MakeShared<FCataclysmBodyShapes>();
	Body->RegisterOnBoneTransformsFinalizedDelegate(FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateWeakLambda(
		Body, [Shapes = Entry.Shapes]()
		{
			Shapes->ForgetTheReach();
		}));
}

void UCataclysmBodyParts::SignOut(const ACataclysmCharacterBase* Character)
{
	SignedIn.RemoveAll([Character](const FSignedIn& Each)
	{
		return !Each.Character.IsValid(/*bEvenIfPendingKill=*/true)
			|| Each.Character.Get(/*bEvenIfPendingKill=*/true) == Character;
	});
}

FCataclysmBodyShapes* UCataclysmBodyParts::ShapesOf(const ACataclysmCharacterBase* Character)
{
	const FSignedIn* Found = SignedIn.FindByPredicate([Character](const FSignedIn& Each)
	{
		return Each.Character.Get() == Character;
	});
	return Character && Found ? Found->Shapes.Get() : nullptr;
}

TArray<ACataclysmCharacterBase*> UCataclysmBodyParts::MayReachInto(const FVector& Centre, float RadiusCm)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(CataclysmBodyPartsMayReach);
	TArray<ACataclysmCharacterBase*> Found;
	for (const FSignedIn& Each : SignedIn)
	{
		// COLLISION SWITCHED OFF hides a character from every search: a dead one, and the Psyker while it is split.
		ACataclysmCharacterBase* Character = Each.Character.Get();
		if (Character && Character->GetActorEnableCollision()
			&& Each.Shapes->MayReach(*Character->GetMesh(), Centre, RadiusCm))
		{
			Found.Add(Character);
		}
	}
	return Found;
}

bool UCataclysmBodyParts::Touches(const ACataclysmCharacterBase* Character, const FVector& Centre, float RadiusCm)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(CataclysmBodyPartsTouches);
	FCataclysmBodyShapes* Shapes = ShapesOf(Character);
	return Shapes && Character->GetActorEnableCollision()
		&& Shapes->TouchedBySphere(*Character->GetMesh(), Centre, RadiusCm);
}

ACataclysmCharacterBase* UCataclysmBodyParts::FirstMetByRay(const FVector& From, const FVector& To)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(CataclysmBodyPartsRay);
	ACataclysmCharacterBase* First = nullptr;
	float NearestCm = TNumericLimits<float>::Max();
	for (const FSignedIn& Each : SignedIn)
	{
		ACataclysmCharacterBase* Character = Each.Character.Get();
		float DistanceCm = 0.0f;
		FVector Point;
		int32 Part = INDEX_NONE;
		if (Character && Character->GetActorEnableCollision()
			&& Each.Shapes->MetByRay(*Character->GetMesh(), From, To, DistanceCm, Point, Part) && DistanceCm < NearestCm)
		{
			NearestCm = DistanceCm;
			First = Character;
		}
	}
	return First;
}
