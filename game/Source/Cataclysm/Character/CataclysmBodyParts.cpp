// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmBodyParts.h"

#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCharacterBase.h"
#include "Chaos/GeometryQueries.h"
#include "Chaos/ImplicitObject.h"
#include "Chaos/ShapeInstance.h"
#include "Chaos/Sphere.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/HitResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Physics/Experimental/ChaosInterfaceUtils.h"
#include "Physics/PhysicsInterfaceTypes.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ProfilingDebugging/CpuProfilerTrace.h"

namespace CataclysmBodyPartsAsMade
{
	/** By how much the body is drawn larger than the rules know it: `ACataclysmCharacterBase::FigureScale`. */
	static double DrawnLargerBy(const USkeletalMeshComponent& Body)
	{
		const ACataclysmCharacterBase* const Its = Cast<ACataclysmCharacterBase>(Body.GetOwner());
		return Its ? static_cast<double>(Its->FigureScale()) : 1.0;
	}

	/**
	 * Where the body stands AS THE RULES KNOW IT: a player's height is for the eye only, so its arms and legs are struck where and as
	 * large as the body was made, the same for everybody. The body's own origin is its feet, which do not move.
	 */
	static FTransform AsTheRulesKnowIt(const USkeletalMeshComponent& Body, const FTransform& InWorld)
	{
		const double LargerBy = DrawnLargerBy(Body);
		if (LargerBy == 1.0)
		{
			return InWorld;
		}
		FTransform Known = InWorld;
		Known.SetScale3D(InWorld.GetScale3D() / LargerBy);
		return Known;
	}
}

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

bool FCataclysmBodyShapes::ReachIsOf(const USkeletalMeshComponent& Body) const
{
	// WHAT MAKES A REACH OLD. A new pose: it calls `ForgetTheReach`, but after its clip's notifies, and a model put back into
	// its first pose never does. The engine writes each pose into the other of two buffers and gives it a number, which two
	// poses of one frame share, so the number and the buffer tell such a pose apart. Another model, and another size.
	// THE FRAME NUMBER IS NOT ASKED: a pose that nothing changed reaches as far in the next frame.
	return bReachKnown && KnownForPose == Body.GetBoneTransformRevisionNumber()
		&& KnownForBones == Body.GetComponentSpaceTransforms().GetData() && KnownForModel == Body.GetSkinnedAsset()
		&& KnownForScale == Body.GetComponentScale();
}

bool FCataclysmBodyShapes::IsWithinTheReach(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm) const
{
	return FVector::DistSquared(FCataclysmBodySlide::StandsByTheRules(Body).GetLocation(), Centre) <= FMath::Square(ReachCm + RadiusCm + BodyPartRoundingCm);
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

	if (ReachIsOf(Body))
	{
		return;
	}
	const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
	bReachKnown = true;
	KnownForPose = Body.GetBoneTransformRevisionNumber();
	KnownForBones = Bones.GetData();
	KnownForModel = Body.GetSkinnedAsset();
	// THE SIZE IT IS DRAWN AT is what makes a reach old; THE SIZE THE RULES KNOW is what the parts are made at.
	KnownForScale = Body.GetComponentScale();

	ReachCm = 0.0;
	const FTransform InWorld = CataclysmBodyPartsAsMade::AsTheRulesKnowIt(Body, Body.GetComponentTransform());
	const FVector Scale = InWorld.GetScale3D();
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
	if (IsWithinTheReach(Body, Centre, RadiusCm))
	{
		return true;
	}
	if (ReachIsOf(Body))
	{
		return false;
	}
	BringUpToDate(Body);
	return IsWithinTheReach(Body, Centre, RadiusCm);
}

bool FCataclysmBodyShapes::TouchedBySphere(const USkeletalMeshComponent& Body, const FVector& Centre, float RadiusCm,
										   TArray<int32>* OutParts)
{
	if (RadiusCm <= 0.0f || !Body.IsRegistered())
	{
		return false;
	}
	BringUpToDate(Body);
	if (!IsWithinTheReach(Body, Centre, RadiusCm))
	{
		return false;
	}
	const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
	// WHERE THE RULES HAVE IT, and not where a push is still seen to carry it.
	const FTransform InWorld = CataclysmBodyPartsAsMade::AsTheRulesKnowIt(Body, FCataclysmBodySlide::StandsByTheRules(Body));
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
	if (Direction.IsZero() || !Body.IsRegistered())
	{
		return false;
	}
	BringUpToDate(Body);
	if (!IsWithinTheReach(Body, FMath::ClosestPointOnSegment(FCataclysmBodySlide::StandsByTheRules(Body).GetLocation(), From, To), 0.0f))
	{
		return false;
	}
	const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
	const FTransform InWorld = CataclysmBodyPartsAsMade::AsTheRulesKnowIt(Body, FCataclysmBodySlide::StandsByTheRules(Body));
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
				// BEGUN INSIDE THIS PART, so nothing is nearer. THE ENGINE REFUSES A RAY OF NO LENGTH (`ensure(Length > 0)`), and its
				// refusal stopped the owner's game for 0.6 s on 2027-01-01: a minion struck from within a large enemy.
				if (LengthCm <= 0.0)
				{
					return true;
				}
			}
		}
	}
	return bMet;
}

UCataclysmBodyParts* UCataclysmBodyParts::In(const UWorld* World)
{
	return World ? World->GetSubsystem<UCataclysmBodyParts>() : nullptr;
}

void UCataclysmBodyParts::Deinitialize()
{
	SignedIn.Reset();
	Super::Deinitialize();
}

void UCataclysmBodyParts::SignIn(ACataclysmCharacterBase* Character)
{
	USkeletalMeshComponent* Body = Character ? Character->GetMesh() : nullptr;
	if (!Body || !Character->BodyPartsCanBeStruck() || ShapesOf(Character))
	{
		return;
	}
	FCataclysmSignedInBody& Entry = SignedIn.AddDefaulted_GetRef();
	Entry.Character = Character;
	Entry.Body = Body;
	Entry.Shapes = MakeShared<FCataclysmBodyShapes>();
	Entry.NewPose = Body->RegisterOnBoneTransformsFinalizedDelegate(
		FOnBoneTransformsFinalizedMultiCast::FDelegate::CreateWeakLambda(Body, [Shapes = Entry.Shapes]()
		{
			Shapes->ForgetTheReach();
		}));
}

void UCataclysmBodyParts::SignOut(const ACataclysmCharacterBase* Character)
{
	SignedIn.RemoveAll([Character](const FCataclysmSignedInBody& Each)
	{
		if (Each.Character != Character)
		{
			return false;
		}
		if (Each.Body)
		{
			Each.Body->UnregisterOnBoneTransformsFinalizedDelegate(Each.NewPose);
		}
		return true;
	});
}

FCataclysmBodyShapes* UCataclysmBodyParts::ShapesOf(const ACataclysmCharacterBase* Character)
{
	const FCataclysmSignedInBody* Found = SignedIn.FindByPredicate([Character](const FCataclysmSignedInBody& Each)
	{
		return Each.Character == Character;
	});
	return Character && Found ? Found->Shapes.Get() : nullptr;
}

UCataclysmBodyParts::FNearOnes UCataclysmBodyParts::MayReachInto(const FVector& Centre, float RadiusCm)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(CataclysmBodyPartsMayReach);
	FNearOnes Found;
	for (const FCataclysmSignedInBody& Each : SignedIn)
	{
		// COLLISION SWITCHED OFF hides a character from every search: a dead one, and the Psyker while it is split.
		if (Each.Body && Each.Shapes->MayReach(*Each.Body, Centre, RadiusCm) && Each.Character
			&& Each.Character->GetActorEnableCollision())
		{
			Found.Add({Each.Character, Each.Body, Each.Shapes.Get()});
		}
	}
	return Found;
}

bool UCataclysmBodyParts::Touches(const FNear& Near, const FVector& Centre, float RadiusCm)
{
	TRACE_CPUPROFILER_EVENT_SCOPE(CataclysmBodyPartsTouches);
	return Near.Shapes->TouchedBySphere(*Near.Body, Centre, RadiusCm);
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
	for (const FCataclysmSignedInBody& Each : SignedIn)
	{
		if (!Each.Body
			|| !Each.Shapes->MayReach(*Each.Body, FMath::ClosestPointOnSegment(FCataclysmBodySlide::StandsByTheRules(*Each.Body).GetLocation(), From, To), 0.0f)
			|| !Each.Character || !Each.Character->GetActorEnableCollision())
		{
			continue;
		}
		float DistanceCm = 0.0f;
		FVector Point;
		int32 Part = INDEX_NONE;
		if (Each.Shapes->MetByRay(*Each.Body, From, To, DistanceCm, Point, Part) && DistanceCm < NearestCm)
		{
			NearestCm = DistanceCm;
			First = Each.Character;
		}
	}
	return First;
}

AActor* UCataclysmBodyParts::NearerOf(const FHitResult& Capsule, const FVector& From, const FVector& Toward, float LengthCm)
{
	AActor* Nearer = FirstMetByRay(From, From + Toward * (Capsule.bBlockingHit ? Capsule.Distance : LengthCm));
	return Nearer ? Nearer : Capsule.GetActor();
}
