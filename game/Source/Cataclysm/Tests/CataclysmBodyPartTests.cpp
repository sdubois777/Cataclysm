// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Animation/AnimSequence.h"
#include "AssetCompilingManager.h"
#include "Character/CataclysmBodyParts.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmVoidlingCharacter.h"
#include "CollisionQueryParams.h"
#include "CollisionShape.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/HitResult.h"
#include "Engine/OverlapResult.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "ReferenceSkeleton.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/UObjectIterator.h"

/**
 * A character's arms, legs and tail can be struck without being in the physics scene. Issue #3032.
 *
 * WHAT IS CHECKED. The first test asks the new search and the physics scene the same thousands of questions, for every
 * model a character of the game wears here. The others ask the game's own search with a sphere of 3 cm at the part that
 * stands out farthest, where the capsule is not: in the frame a creature appears, is pulled, grows, dies or is destroyed,
 * and in every frame of a swing.
 */
namespace CataclysmBodyPartTest
{
	/** A frame at 60 a second. */
	constexpr float Frame = 1.0f / 60.0f;

	/** One frame of the whole world. `GFrameCounter` FIRST: the engine runs a tick function only once for a frame number. */
	void TickOnce(UWorld* World)
	{
		++GFrameCounter;
		World->Tick(LEVELTICK_All, Frame);
	}

	/** The mannequin, which is in git with its physics asset, so nothing that wears it depends on the Paragon art. */
	USkeletalMesh* Mannequin()
	{
		USkeletalMesh* Model = Cast<USkeletalMesh>(FSoftObjectPath(ACataclysmPlayerCharacter::BodyMeshPath).TryLoad());
		// THE EDITOR MAKES A MODEL READY IN THE BACKGROUND, and one that is not ready has no body parts.
		FAssetCompilingManager::Get().FinishAllCompilation();
		return Model;
	}

	/** Every class of ours made from this one that a world can hold, by name. */
	TArray<UClass*> EveryKindOf(const UClass* Base)
	{
		TArray<UClass*> Kinds;
		for (TObjectIterator<UClass> It; It; ++It)
		{
			if (It->IsChildOf(Base) && It->IsNative() && !It->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists))
			{
				Kinds.Add(*It);
			}
		}
		Kinds.Sort([](const UClass& A, const UClass& B) { return A.GetName() < B.GetName(); });
		return Kinds;
	}

	/** While one lives, the Voidlings that are made wear bodies of their own, or the old one. */
	struct FScopedOwnBodies
	{
		IConsoleVariable* const Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.OwnBodies"));
		const int32 WasSet = Switch ? Switch->GetInt() : 0;
		explicit FScopedOwnBodies(int32 To) { Set(To); }
		~FScopedOwnBodies() { Set(WasSet); }
		void Set(int32 To) const
		{
			if (Switch)
			{
				Switch->SetWithCurrentPriority(To);
			}
		}
	};

	/**
	 * What of a character a search of the physics scene would find besides its capsule, by name: a model with bodies there, and
	 * anything else that is told to be found as a character is. Empty for one that is as it should be.
	 */
	FString InTheSceneBesideItsCapsule(const ACataclysmCharacterBase& Character)
	{
		TArray<FString> Found;
		TInlineComponentArray<UPrimitiveComponent*> Components(&Character);
		for (const UPrimitiveComponent* Each : Components)
		{
			const USkeletalMeshComponent* const WithBones = Cast<USkeletalMeshComponent>(Each);
			const int32 Bodies = WithBones ? WithBones->Bodies.Num() : 0;
			const bool bFoundAsACharacter = Each != Character.GetCapsuleComponent() && Each->IsQueryCollisionEnabled()
				&& Each->GetCollisionObjectType() == ECC_Pawn;
			if (Bodies > 0 || bFoundAsACharacter)
			{
				Found.Add(FString::Printf(TEXT("%s (%d bodies)"), *Each->GetName(), Bodies));
			}
		}
		return FString::Join(Found, TEXT(", "));
	}

	/** A creature with real body parts, and another that looks for it with the game's own search. */
	struct FDressed
	{
		ACataclysmEnemyCharacter* Creature = nullptr;
		ACataclysmEnemyCharacter* Seeker = nullptr;
		USkeletalMeshComponent* Body = nullptr;

		/** The part that stands out farthest from the creature's middle, and its own middle seen from its bone. */
		int32 OutermostBone = INDEX_NONE;
		FVector MiddleInBone = FVector::ZeroVector;

		/** NO FRAME PASSES HERE, so a creature is asked about in the frame it appears. */
		explicit FDressed(UWorld* World, const FVector& Where = FVector::ZeroVector)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			USkeletalMesh* Model = Mannequin();
			Seeker = World->SpawnActor<ACataclysmEnemyCharacter>(Where + FVector(3000.0f, 0.0f, 0.0f), FRotator::ZeroRotator,
																Params);
			Creature = World->SpawnActor<ACataclysmEnemyCharacter>(Where, FRotator::ZeroRotator, Params);
			if (!Creature || !Seeker || !Model || !Model->GetPhysicsAsset())
			{
				return;
			}

			// THE SEEKER FINDS ONLY THE OTHER SIDE, and a small capsule leaves nothing but a part to be found at a hand.
			Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Creature->GetCapsuleComponent()->SetCapsuleSize(10.0f, 10.0f);
			Body = Creature->GetMesh();
			Body->SetSkeletalMesh(Model);

			// NOTHING IS DRAWN IN A TEST, so the bones are asked for in every frame by hand.
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body->bEnableUpdateRateOptimizations = false;

			double Farthest = 0.0;
			for (const USkeletalBodySetup* Part : Model->GetPhysicsAsset()->SkeletalBodySetups)
			{
				const int32 Bone = Part ? Body->GetBoneIndex(Part->BoneName) : INDEX_NONE;
				if (Bone == INDEX_NONE)
				{
					continue;
				}
				const FVector Middle = Part->AggGeom.CalcAABB(Body->GetBoneTransform(Bone)).GetCenter();
				const double Away = FVector::Dist2D(Middle, Creature->GetActorLocation());
				if (Away > Farthest)
				{
					Farthest = Away;
					OutermostBone = Bone;
					MiddleInBone = Body->GetBoneTransform(Bone).InverseTransformPosition(Middle);
				}
			}
		}

		/** Where the outermost part is DRAWN now. A push or a pull is seen a moment later than the rules have it. */
		FVector WhereItIsDrawn() const
		{
			return Body->GetBoneTransform(OutermostBone).TransformPosition(MiddleInBone);
		}

		/** Where the outermost part belongs now by the rules, from the pose and the place of the body. */
		FVector WhereItBelongs() const
		{
			const FTransform InTheModel = Body->GetBoneTransform(OutermostBone).GetRelativeTransform(Body->GetComponentTransform());
			return (InTheModel * FCataclysmBodySlide::StandsByTheRules(*Body)).TransformPosition(MiddleInBone);
		}

		/** Whether the search every round area uses finds the creature within 3 cm of a point. */
		bool FoundAt(const FVector& Where) const
		{
			return UCataclysmTargeting::FindEnemiesInSphere(Seeker->GetWorld(), Seeker, Where, 3.0f).Contains(Creature);
		}

		/** The set-up every test here needs: a body with parts, and one of them found where the capsule is not. */
		bool IsReady(FAutomationTestBase& Test) const
		{
			if (!Test.TestNotNull(TEXT("set-up: a creature wearing the mannequin"), Body)
				|| !Test.TestTrue(TEXT("set-up: one of its parts stands out"), OutermostBone != INDEX_NONE))
			{
				return false;
			}
			return Test.TestTrue(TEXT("set-up: it is more than 20 cm from the middle, so outside the capsule of 10 cm"),
								 FVector::Dist2D(WhereItBelongs(), Creature->GetActorLocation()) > 20.0)
				&& Test.TestTrue(TEXT("in the frame it appears, the search finds the creature at that part"),
								 FoundAt(WhereItBelongs()))
				&& Test.TestFalse(TEXT("and not two metres above it"),
								  FoundAt(WhereItBelongs() + FVector(0.0f, 0.0f, 200.0f)));
		}
	};
}

#define CATACLYSM_BODY_PART_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, \
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

// `ApplyEditedComponentSpaceTransforms` is an editor's. These tests run in one; the packaged game only compiles them.
#if WITH_EDITOR
namespace CataclysmBodyPartTest
{
	/** What the comparison of one model came to. */
	struct FBodyPartTally
	{
		int32 Spheres = 0;
		int32 SpheresThatTouched = 0;
		int32 Rays = 0;
		int32 RaysThatMet = 0;
		/** Questions within 0.1 cm of an edge, which the two sides answered differently. Counted and printed only. */
		int32 AtAnEdge = 0;
		int32 Wrong = 0;
		double FarthestApartCm = 0.0;
		/** The first wrong answer, in words. */
		FString First;

		void Note(const FString& What)
		{
			First = Wrong++ == 0 ? What : First;
		}
	};

	/**
	 * Every model a character of this game wears here, each once: every class is put into a world and looked at.
	 *
	 * @param OutBare  the classes that wear no model with body parts here, by name: those whose art is missing, and the few
	 *                 that never have one
	 */
	TArray<USkeletalMesh*> EveryModelWorn(TArray<FString>& OutBare)
	{
		TArray<USkeletalMesh*> Models = {Mannequin()};
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!World)
		{
			return Models;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		TArray<UClass*> Kinds = EveryKindOf(ACataclysmEnemyCharacter::StaticClass());
		// AND THE VOIDLING ONCE MORE, last: in the old body among the others and here in one of its own.
		const FScopedOwnBodies OwnBodies(0);
		const int32 InTheOldBody = Kinds.Num();
		Kinds.Add(ACataclysmVoidlingCharacter::StaticClass());
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 Index = 0; Index < Kinds.Num(); ++Index)
		{
			UClass* const Kind = Kinds[Index];
			OwnBodies.Set(Index < InTheOldBody ? 0 : 1);
			ACataclysmEnemyCharacter* Made =
				World->SpawnActor<ACataclysmEnemyCharacter>(Kind, FVector::ZeroVector, FRotator::ZeroRotator, Params);
			if (!Made)
			{
				OutBare.Add(Kind->GetName() + TEXT(" (not made)"));
				continue;
			}
			USkeletalMesh* Model = Made->GetMesh()->GetSkeletalMeshAsset();
			if (Model && Model->GetPhysicsAsset())
			{
				Models.AddUnique(Model);
			}
			else
			{
				OutBare.Add(Kind->GetName());
			}
			Made->Destroy();
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
		return Models;
	}

	/**
	 * A pose no clip has: every bone turned up to `Degrees` from where the model has it, and one in eight grown or shrunk by
	 * up to a fifth. The parts lie across each other and point everywhere, which asks more of the shapes than a clip does.
	 */
	void PoseAtRandom(USkeletalMeshComponent* Body, float Degrees, FRandomStream& Random)
	{
		const FReferenceSkeleton& Bones = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		const TArray<FTransform>& Rest = Bones.GetRefBonePose();
		TArray<FTransform>& Pose = Body->GetEditableComponentSpaceTransforms();
		for (int32 Bone = 0; Bone < Rest.Num() && Bone < Pose.Num(); ++Bone)
		{
			FTransform Local = Rest[Bone];
			Local.SetRotation(Local.GetRotation()
							  * FQuat(Random.VRand(), FMath::DegreesToRadians(Random.FRandRange(-Degrees, Degrees))));
			if (Degrees > 0.0f && Bone > 0 && Random.RandHelper(8) == 0)
			{
				Local.SetScale3D(Local.GetScale3D() * Random.FRandRange(0.8f, 1.2f));
			}
			const int32 Parent = Bones.GetParentIndex(Bone);
			Pose[Bone] = Parent == INDEX_NONE ? Local : Local * Pose[Parent];
		}
		// A GAME'S NEW POSE COMES WITH A NEW FRAME, and so does this one.
		++GFrameCounter;
		Body->ApplyEditedComponentSpaceTransforms();
		Body->UpdateKinematicBonesToAnim(Body->GetComponentSpaceTransforms(), ETeleportType::TeleportPhysics,
										 /*bNeedsSkinning=*/false, EAllowKinematicDeferral::DisallowDeferral);
	}

	/** The parts of the model that a sphere touches in the physics scene, by their place in the asset's list. */
	TArray<int32> PartsTouchedInTheScene(const USkeletalMeshComponent* Body, const FVector& Centre, float RadiusCm)
	{
		TArray<int32> Touched;
		for (int32 Index = 0; Index < Body->Bodies.Num(); ++Index)
		{
			const FBodyInstance* Part = Body->Bodies[Index];
			if (Part && Part->IsValidBodyInstance()
				&& Part->OverlapTest(Centre, FQuat::Identity, FCollisionShape::MakeSphere(RadiusCm)))
			{
				Touched.Add(Index);
			}
		}
		return Touched;
	}

	/** Whether the physics scene's own search, the one the game used, finds this body in a sphere. */
	bool TheSceneFinds(const USkeletalMeshComponent* Body, const FVector& Centre, float RadiusCm)
	{
		TArray<FOverlapResult> Overlaps;
		Body->GetWorld()->OverlapMultiByObjectType(Overlaps, Centre, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn),
												   FCollisionShape::MakeSphere(RadiusCm));
		return Overlaps.ContainsByPredicate([Body](const FOverlapResult& Each) { return Each.GetComponent() == Body; });
	}

	/** Where a ray first meets this body in the physics scene. The capsule is switched off, so nothing is before it. */
	bool TheSceneMeets(const USkeletalMeshComponent* Body, const FVector& From, const FVector& To, FHitResult& Out)
	{
		return Body->GetWorld()->LineTraceSingleByObjectType(Out, From, To, FCollisionObjectQueryParams(ECC_Pawn))
			&& Out.GetComponent() == Body;
	}

	void CompareSpheres(const USkeletalMeshComponent* Body, FCataclysmBodyShapes& Shapes, int32 Count, FRandomStream& Random,
						FBodyPartTally& Tally)
	{
		const UPhysicsAsset* Asset = Body->GetPhysicsAsset();
		for (int32 Each = 0; Each < Count; ++Each)
		{
			// NEAR THE EDGE OF ONE PART, where the two sides could differ: from inside it to a little outside.
			const USkeletalBodySetup* Part = Asset->SkeletalBodySetups[Random.RandHelper(Asset->SkeletalBodySetups.Num())];
			const int32 Bone = Body->GetBoneIndex(Part->BoneName);
			if (Bone == INDEX_NONE)
			{
				continue;
			}
			const FBox Box = Part->AggGeom.CalcAABB(Body->GetBoneTransform(Bone));
			const float RadiusCm = 3.0f * FMath::Pow(800.0f / 3.0f, Random.GetFraction());
			const FVector Centre = Box.GetCenter()
				+ Random.VRand() * (RadiusCm + Random.FRandRange(-0.3f, 1.1f) * Box.GetExtent().Size());

			TArray<int32> New;
			const bool bNew = Shapes.TouchedBySphere(*Body, Centre, RadiusCm, &New);
			const TArray<int32> Old = PartsTouchedInTheScene(Body, Centre, RadiusCm);
			++Tally.Spheres;
			Tally.SpheresThatTouched += Old.IsEmpty() ? 0 : 1;
			if (New == Old && bNew == TheSceneFinds(Body, Centre, RadiusCm)
				&& bNew == Shapes.TouchedBySphere(*Body, Centre, RadiusCm))
			{
				continue;
			}
			if (PartsTouchedInTheScene(Body, Centre, RadiusCm - 0.1f) != PartsTouchedInTheScene(Body, Centre, RadiusCm + 0.1f))
			{
				++Tally.AtAnEdge;
				continue;
			}
			Tally.Note(FString::Printf(TEXT("a sphere of %.2f cm at %s touches %d parts in the scene and %d now"), RadiusCm,
									   *Centre.ToString(), Old.Num(), New.Num()));
		}
	}

	void CompareRays(const USkeletalMeshComponent* Body, FCataclysmBodyShapes& Shapes, int32 Count, FRandomStream& Random,
					 FBodyPartTally& Tally)
	{
		const UPhysicsAsset* Asset = Body->GetPhysicsAsset();
		for (int32 Each = 0; Each < Count; ++Each)
		{
			const USkeletalBodySetup* Part = Asset->SkeletalBodySetups[Random.RandHelper(Asset->SkeletalBodySetups.Num())];
			const int32 Bone = Body->GetBoneIndex(Part->BoneName);
			if (Bone == INDEX_NONE)
			{
				continue;
			}
			const FBox Box = Part->AggGeom.CalcAABB(Body->GetBoneTransform(Bone));
			const FVector Through = Box.GetCenter() + Random.VRand() * Box.GetExtent().Size() * Random.FRandRange(0.0f, 1.2f);
			const FVector From = Through + Random.VRand() * 1500.0;
			const FVector To = From + (Through - From) * 2.0;

			FHitResult Old;
			const bool bOld = TheSceneMeets(Body, From, To, Old);
			float DistanceCm = 0.0f;
			FVector Point = FVector::ZeroVector;
			int32 Index = INDEX_NONE;
			const bool bNew = Shapes.MetByRay(*Body, From, To, DistanceCm, Point, Index);
			++Tally.Rays;
			Tally.RaysThatMet += bOld ? 1 : 0;
			const double ApartCm = bOld && bNew ? FVector::Dist(Old.ImpactPoint, Point) : 0.0;
			const bool bSamePart = !bNew || Asset->SkeletalBodySetups[Index]->BoneName == Old.BoneName;
			// TWO PARTS THAT LIE IN ONE PLACE ARE BOTH MET THERE, and either is a right answer: the scene itself says that the
			// part named now is at that point too (two bones of the Psyker's wings, 2026-12-24).
			const bool bBothAreThere =
				bOld && bNew && !bSamePart && PartsTouchedInTheScene(Body, Point, 0.1f).Contains(Index);
			if (bOld == bNew && (!bNew || ((bSamePart || bBothAreThere) && ApartCm < 1.0)))
			{
				Tally.FarthestApartCm = FMath::Max(Tally.FarthestApartCm, ApartCm);
				continue;
			}

			// AT AN EDGE when the same ray, moved by a tenth of a centimetre, gets another answer from the scene itself.
			FVector Side, Up;
			(To - From).GetSafeNormal().FindBestAxisVectors(Side, Up);
			bool bEdge = false;
			for (const FVector& Aside : {Side, -Side, Up, -Up})
			{
				FHitResult Beside;
				const bool bBeside = TheSceneMeets(Body, From + Aside * 0.1, To + Aside * 0.1, Beside);
				bEdge |= bBeside != bOld || (bBeside && Beside.BoneName != Old.BoneName)
					|| (bBeside && FMath::Abs(Beside.Distance - Old.Distance) > 1.0f);
			}
			if (bEdge)
			{
				++Tally.AtAnEdge;
				continue;
			}
			Tally.Note(FString::Printf(TEXT("a ray from %s to %s meets %s in the scene and %s now, %.3f cm apart"),
									   *From.ToString(), *To.ToString(), bOld ? *Old.BoneName.ToString() : TEXT("nothing"),
									   bNew ? *Asset->SkeletalBodySetups[Index]->BoneName.ToString() : TEXT("nothing"),
									   ApartCm));
		}
	}

	/**
	 * Rays that begin inside a part, often inside two or three at once, as one from a minion that stands within a large enemy does.
	 * They are met after no way at all. A PART ASKED ABOUT WITH THE LENGTH OF NOTHING THAT IS THEN LEFT fails the engine's own check,
	 * which is logged as an error and so fails the test that is running (the first time in each run of the editor).
	 */
	int32 CastFromInsideEachPart(const USkeletalMeshComponent* Body, FCataclysmBodyShapes& Shapes, FBodyPartTally& Tally)
	{
		int32 Cast = 0;
		for (const USkeletalBodySetup* Part : Body->GetPhysicsAsset()->SkeletalBodySetups)
		{
			const int32 Bone = Body->GetBoneIndex(Part->BoneName);
			const FVector Inside = Bone == INDEX_NONE
				? FVector::ZeroVector : Part->AggGeom.CalcAABB(Body->GetBoneTransform(Bone)).GetCenter();
			if (Bone == INDEX_NONE || !Shapes.TouchedBySphere(*Body, Inside, 0.01f))
			{
				continue;
			}
			for (const FVector& Out : {FVector::ForwardVector, FVector::RightVector, FVector::UpVector})
			{
				float DistanceCm = -1.0f;
				FVector Point = FVector::ZeroVector;
				int32 Index = INDEX_NONE;
				const bool bMet = Shapes.MetByRay(*Body, Inside, Inside + Out * 300.0, DistanceCm, Point, Index);
				++Cast;
				if (!bMet || DistanceCm > 0.02f)
				{
					Tally.Note(FString::Printf(TEXT("a ray that begins inside %s %s, after %.3f cm"), *Part->BoneName.ToString(),
											   bMet ? TEXT("is met") : TEXT("meets nothing"), DistanceCm));
				}
			}
		}
		return Cast;
	}
}

/**
 * The heart of it: what the parts answer now is what the physics scene answered. For every model, in four poses and three
 * sizes, the same spheres and rays are asked of both: the same creature, the same parts, and a ray's point within 1 cm.
 * THE SCENE'S SIDE IS THE ENGINE'S OWN: the body gets its collision back for this test, so its parts are in the scene again.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartComparisonTest,
	"Cataclysm.BodyParts.EveryModelIsStruckWhereThePhysicsSceneHadIt")
{
	using namespace CataclysmBodyPartTest;

	TArray<FString> Bare;
	const TArray<USkeletalMesh*> Models = EveryModelWorn(Bare);
	AddInfo(FString::Printf(TEXT("BODY PARTS: %d classes wear no model with body parts here: %s"), Bare.Num(),
							*FString::Join(Bare, TEXT(", "))));
	int32 Compared = 0;
	for (USkeletalMesh* Model : Models)
	{
		if (!TestNotNull(TEXT("set-up: a model"), Model))
		{
			continue;
		}
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (!TestNotNull(TEXT("set-up: a world"), World))
		{
			return false;
		}
		ON_SCOPE_EXIT { World->DestroyWorld(false); };
		ACataclysmEnemyCharacter* Creature =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(4000.0f, -7000.0f, 300.0f), FRotator(0.0f, 37.0f, 0.0f));
		UCataclysmBodyParts* Parts = UCataclysmBodyParts::In(World);
		FCataclysmBodyShapes* Shapes = Parts ? Parts->ShapesOf(Creature) : nullptr;
		if (!TestNotNull(TEXT("set-up: a creature that is signed in"), Shapes))
		{
			return false;
		}
		Creature->GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		USkeletalMeshComponent* Body = Creature->GetMesh();
		Body->SetSkeletalMesh(Model);
		Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		if (!TestTrue(FString::Printf(TEXT("set-up: %s has its parts in the scene"), *Model->GetName()),
					  Body->Bodies.Num() > 0 && Body->Bodies.Num() == Body->GetPhysicsAsset()->SkeletalBodySetups.Num()))
		{
			continue;
		}

		FRandomStream Random(3032 + Compared);
		FBodyPartTally Tally;
		int32 FromInside = 0;
		for (const float Size : {1.0f, 0.7f, 1.9f})
		{
			Creature->SetActorScale3D(FVector(Size));
			for (const float Degrees : {0.0f, 15.0f, 40.0f, 90.0f})
			{
				PoseAtRandom(Body, Degrees, Random);
				CompareSpheres(Body, *Shapes, /*Count=*/170, Random, Tally);
				CompareRays(Body, *Shapes, /*Count=*/42, Random, Tally);
				FromInside += CastFromInsideEachPart(Body, *Shapes, Tally);
			}
		}
		++Compared;
		TestTrue(FString::Printf(TEXT("%s: rays were cast from inside its parts too"), *Model->GetName()), FromInside > 0);
		AddInfo(FString::Printf(TEXT("BODY PARTS: %s, %d parts: %d spheres, %d of them touching; %d rays, %d of them meeting, ")
								TEXT("at most %.4f cm apart; %d at an edge; %d wrong"),
								*Model->GetName(), Body->Bodies.Num(), Tally.Spheres, Tally.SpheresThatTouched, Tally.Rays,
								Tally.RaysThatMet, Tally.FarthestApartCm, Tally.AtAnEdge, Tally.Wrong));
		TestEqual(FString::Printf(TEXT("%s: wrong answers, the first being: %s"), *Model->GetName(), *Tally.First),
				  Tally.Wrong, 0);
		TestTrue(FString::Printf(TEXT("%s: the questions were good ones, some touching and some not"), *Model->GetName()),
				 Tally.SpheresThatTouched > Tally.Spheres / 10 && Tally.SpheresThatTouched < Tally.Spheres
					 && Tally.RaysThatMet > Tally.Rays / 10 && Tally.RaysThatMet < Tally.Rays);
		TestTrue(FString::Printf(TEXT("%s: fewer than one in fifty at an edge"), *Model->GetName()),
				 Tally.AtAnEdge * 50 < Tally.Spheres + Tally.Rays);
	}
	TestTrue(TEXT("at least the mannequin was compared"), Compared > 0);
	if (Compared < 5)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("only %d models were compared, because the Paragon art is not here; the creatures' own are not checked"),
			Compared));
	}
	return true;
}

/**
 * Two poses in one frame, as when a clip's notify searches or a creature is put into its first pose again: each is struck
 * where it is. The first is folded up small, so the second reaches far outside what was worked out for the first.
 *
 * TWO WAYS, because two things tell the poses apart. A pose put in by hand makes no call when it is finished, so only the
 * buffer it is in gives it away. After two poses that do call, the buffer and the number are those of the first again.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartTwoPosesTest,
	"Cataclysm.BodyParts.TwoPosesOfOneFrameAreEachStruckWhereTheyAre")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDressed Dressed(World);
	const FString ClipPath = FString::Printf(TEXT("%s/%s.%s"), ACataclysmPlayerCharacter::AttackAnimationFolder,
											 ACataclysmPlayerCharacter::AttackAnimationNames[0],
											 ACataclysmPlayerCharacter::AttackAnimationNames[0]);
	UAnimSequence* Swing = Cast<UAnimSequence>(FSoftObjectPath(ClipPath).TryLoad());
	FAssetCompilingManager::Get().FinishAllCompilation();
	if (!Dressed.IsReady(*this) || !TestNotNull(TEXT("set-up: a swing of the mannequin"), Swing))
	{
		return false;
	}
	USkeletalMeshComponent* Body = Dressed.Body;
	FCataclysmBodyShapes* Shapes = UCataclysmBodyParts::In(World)->ShapesOf(Dressed.Creature);

	// THE REST POSE with every bone this much as far from the body's origin. The parts keep their size.
	const auto PoseByHand = [Body](double Share)
	{
		const FReferenceSkeleton& Bones = Body->GetSkeletalMeshAsset()->GetRefSkeleton();
		TArray<FTransform>& Pose = Body->GetEditableComponentSpaceTransforms();
		for (int32 Bone = 0; Bone < Bones.GetRefBonePose().Num() && Bone < Pose.Num(); ++Bone)
		{
			const int32 Parent = Bones.GetParentIndex(Bone);
			FTransform Local = Bones.GetRefBonePose()[Bone];
			Local.SetTranslation(Local.GetTranslation() * Share);
			Pose[Bone] = Parent == INDEX_NONE ? Local : Local * Pose[Parent];
		}
		Body->ApplyEditedComponentSpaceTransforms();
	};
	const auto Bones = [Body]() { return Body->GetComponentSpaceTransforms().GetData(); };

	// WHERE THE HAND IS IN THE CLIP, asked before the frame begins, so that it can be said to lie outside the small pose.
	Body->PlayAnimation(Swing, /*bLooping=*/true);
	Body->TickAnimation(0.1f, /*bNeedsValidRootMotion=*/false);
	Body->RefreshBoneTransforms();
	const FVector InTheClip = Dressed.WhereItBelongs();

	++GFrameCounter;
	PoseByHand(0.2);
	TestTrue(TEXT("the small pose is struck where it is"), Dressed.FoundAt(Dressed.WhereItBelongs()));
	const uint32 Number = Body->GetBoneTransformRevisionNumber();
	const FTransform* First = Bones();
	TestFalse(TEXT("set-up: the hand in the clip is out of the small pose's reach"), Shapes->MayReach(*Body, InTheClip, 3.0f));

	PoseByHand(1.0);
	TestTrue(TEXT("set-up: a second pose of this frame has the same number and the other buffer"),
			 Body->GetBoneTransformRevisionNumber() == Number && Bones() != First);
	TestTrue(TEXT("the second pose is struck where it is"), Dressed.FoundAt(Dressed.WhereItBelongs()));

	PoseByHand(0.2);
	TestTrue(TEXT("a third one, small again, is struck where it is"), Dressed.FoundAt(Dressed.WhereItBelongs()));
	const FTransform* Small = Bones();
	Body->RefreshBoneTransforms();
	Body->RefreshBoneTransforms();
	TestTrue(TEXT("set-up: two finished poses later the number and the buffer are the small pose's again"),
			 Body->GetBoneTransformRevisionNumber() == Number && Bones() == Small);
	TestTrue(TEXT("set-up: and the hand is where the clip has it"), Dressed.WhereItBelongs().Equals(InTheClip, 1.0));
	TestTrue(TEXT("and it is struck there"), Dressed.FoundAt(Dressed.WhereItBelongs()));
	return true;
}
#endif // WITH_EDITOR

/**
 * No character has a body part in the physics scene: neither a creature nor a minion nor the player. That is the saving.
 * A creature's and the player's are asked by the searches instead. A minion's are not: it is found at its capsule alone.
 *
 * IN A WORLD LIKE THE GAME'S. `UWorld::CreateWorld` switches `bEnableTraceCollision` on, which gives a body to everything
 * set to no collision, so that the editor can point at it. The game's worlds have it off, and the packaged game has not got
 * it at all. Until 2026-12-23 this test left it on and found 22 parts of each model.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartNotInTheSceneTest,
	"Cataclysm.BodyParts.NoCharacterHasABodyPartInThePhysicsScene")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
#if WITH_EDITOR
	World->bEnableTraceCollision = false;
#endif

	const FDressed Dressed(World);
	if (!Dressed.IsReady(*this))
	{
		return false;
	}
	ACataclysmMinion* Minion = World->SpawnActor<ACataclysmMinion>(FVector(5000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	const ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0f, 5000.0f, 0.0f), FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("set-up: a minion"), Minion) || !TestNotNull(TEXT("set-up: a player"), Player))
	{
		return false;
	}
	Minion->GetMesh()->SetSkeletalMesh(Mannequin());
	for (const ACataclysmCharacterBase* Each : {static_cast<const ACataclysmCharacterBase*>(Dressed.Creature),
											   static_cast<const ACataclysmCharacterBase*>(Minion),
											   static_cast<const ACataclysmCharacterBase*>(Player)})
	{
		const USkeletalMesh* Model = Each->GetMesh()->GetSkeletalMeshAsset();
		TestTrue(FString::Printf(TEXT("set-up: %s wears a model with parts"), *Each->GetName()),
				 Model && Model->GetPhysicsAsset() && Model->GetPhysicsAsset()->SkeletalBodySetups.Num() > 0);
		TestEqual(FString::Printf(TEXT("%s has no part in the scene"), *Each->GetName()), Each->GetMesh()->Bodies.Num(), 0);
		TestEqual(FString::Printf(TEXT("and whether %s is signed in"), *Each->GetName()),
				  UCataclysmBodyParts::In(World)->ShapesOf(Each) != nullptr, Each != Minion);
		TestTrue(FString::Printf(TEXT("and %s keeps its capsule there"), *Each->GetName()),
				 Each->GetCapsuleComponent()->IsQueryCollisionEnabled());
	}

	// SO THAT NOUGHT MEANS SOMETHING: the same model in the same world has its parts there once it is set to collide.
	Dressed.Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	TestTrue(TEXT("set to collide, the creature's parts are in the scene"), Dressed.Body->Bodies.Num() > 0);
	return true;
}

/**
 * EVERY KIND OF CREATURE, THE PLAYER, AND EVERY KIND OF MINION, one after the other: what is in the physics scene of it is its
 * capsule and nothing else. The one that has more there is named, with the component.
 *
 * WHERE THE MODEL OF A KIND IS NOT HERE it wears the mannequin, so what its class does to its body is checked all the same. A
 * minion is looked at a tick after it is made, when it is dressed, and one that has no body with bones wears the mannequin too.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartEveryKindTest,
	"Cataclysm.BodyParts.EveryKindOfCreatureAndMinionHasOnlyItsCapsuleInThePhysicsScene")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	USkeletalMesh* const Stand = Mannequin();
	if (!TestNotNull(TEXT("set-up: a world"), World) || !TestNotNull(TEXT("set-up: the mannequin"), Stand))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
#if WITH_EDITOR
	World->bEnableTraceCollision = false;
#endif
	const FScopedOwnBodies OwnBodies(1);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	TArray<FString> InTheMannequin;
	int32 Looked = 0;
	const auto LookAt = [&](const FString& Kind, ACataclysmCharacterBase* Made)
	{
		if (!TestNotNull(FString::Printf(TEXT("set-up: %s is made"), *Kind), Made))
		{
			return;
		}
		USkeletalMeshComponent* const Body = Made->GetMesh();
		if (!Body->GetSkeletalMeshAsset() || !Body->GetPhysicsAsset())
		{
			Body->SetSkeletalMesh(Stand);
			InTheMannequin.Add(Kind);
		}
		FAssetCompilingManager::Get().FinishAllCompilation();
		TestTrue(FString::Printf(TEXT("set-up: %s wears a model with parts"), *Kind),
				 Body->GetPhysicsAsset() && Body->GetPhysicsAsset()->SkeletalBodySetups.Num() > 0);
		TestEqual(FString::Printf(TEXT("%s: what is in the physics scene besides its capsule"), *Kind),
				  InTheSceneBesideItsCapsule(*Made), FString());
		++Looked;
	};

	const TArray<UClass*> Kinds = EveryKindOf(ACataclysmCharacterBase::StaticClass());
	for (UClass* const Kind : Kinds)
	{
		ACataclysmCharacterBase* const Made =
			World->SpawnActor<ACataclysmCharacterBase>(Kind, FVector::ZeroVector, FRotator::ZeroRotator, Params);
		LookAt(Kind->GetName(), Made);
		if (Made)
		{
			Made->Destroy();
		}
	}

	TSet<FString> Types;
	for (const FCataclysmMinionBody* const Each : FCataclysmMinionBodies::All())
	{
		if (Each && Each->Skeletal && Each->TypeName)
		{
			Types.Add(Each->TypeName);
		}
	}
	TestTrue(TEXT("set-up: minions with bones: Death's four servants and the Imp"), Types.Num() >= 5);
	ACataclysmPlayerCharacter* const Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	for (const FString& Type : Types)
	{
		ACataclysmMinion* const Made =
			ACataclysmMinion::Spawn(Player, FVector(500.0f, 0.0f, 0.0f), /*Lifetime=*/30.0f, /*bBurns=*/false, Type);
		CataclysmTestWorld::RunClock(World, 0.05f);
		LookAt(TEXT("the player's ") + Type, Made);
		if (Made)
		{
			Made->Destroy();
		}
	}
	TestEqual(TEXT("every one of them was looked at"), Looked, Kinds.Num() + Types.Num());
	TestTrue(TEXT("set-up: more than thirty kinds"), Looked > 30);

	// SO THAT AN EMPTY ANSWER MEANS SOMETHING: one whose model is set to collide is named.
	ACataclysmEnemyCharacter* const Wrong =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector(0.0f, 900.0f, 0.0f), FRotator::ZeroRotator, Params);
	if (TestNotNull(TEXT("set-up: one more creature"), Wrong))
	{
		Wrong->GetMesh()->SetSkeletalMesh(Stand);
		Wrong->GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		TestTrue(TEXT("one whose model is in the scene is named"),
				 InTheSceneBesideItsCapsule(*Wrong).Contains(Wrong->GetMesh()->GetName()));
	}

	if (!InTheMannequin.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("these were looked at in the mannequin, for they have no model with body parts here: %s"),
			*FString::Join(InTheMannequin, TEXT(", "))));
	}
	return true;
}

/**
 * What a minion wears is a picture: an enemy's round area that reaches only its hand misses it, and one that reaches its
 * capsule finds it. A creature in the same model on the same side is found at that hand, so the miss is the minion's.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartMinionTest,
	"Cataclysm.BodyParts.AMinionIsStruckAtItsCapsuleAndNotAtItsHand")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDressed Dressed(World);
	if (!Dressed.IsReady(*this))
	{
		return false;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const FVector Aside(0.0f, 1500.0f, 0.0f);
	ACataclysmMinion* const Minion = World->SpawnActor<ACataclysmMinion>(Aside, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("set-up: a minion"), Minion))
	{
		return false;
	}
	Minion->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
	Minion->GetCapsuleComponent()->SetCapsuleSize(10.0f, 10.0f);
	Minion->GetMesh()->SetSkeletalMesh(Mannequin());
	Minion->GetMesh()->SetRelativeTransform(Dressed.Body->GetRelativeTransform());

	const auto FoundAt = [&](const FVector& Where)
	{
		return UCataclysmTargeting::FindEnemiesInSphere(World, Dressed.Seeker, Where, 3.0f).Contains(Minion);
	};
	const FVector Hand = Minion->GetMesh()->GetBoneTransform(Dressed.OutermostBone).TransformPosition(Dressed.MiddleInBone);
	TestTrue(TEXT("set-up: its hand is outside its capsule"), FVector::Dist2D(Hand, Minion->GetActorLocation()) > 20.0);
	TestFalse(TEXT("a round area at its hand misses it"), FoundAt(Hand));
	TestTrue(TEXT("one at its capsule finds it"), FoundAt(Minion->GetActorLocation()));
	return true;
}

/**
 * All in one frame, without a tick: a creature appears and is struck, is pulled, teleported, moved, grown, dies and is
 * destroyed, and each time the search finds its hand where it is now, and nowhere else.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartSameFrameTest,
	"Cataclysm.BodyParts.WithinOneFrameAPartIsFoundWhereItIsNow")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const uint64 ThisFrame = GFrameCounter;

	const FDressed Dressed(World);
	if (!Dressed.IsReady(*this))
	{
		return false;
	}
	ACataclysmEnemyCharacter* Creature = Dressed.Creature;

	const auto IsHereNow = [&](const TCHAR* After, const FVector& Before)
	{
		TestTrue(FString::Printf(TEXT("set-up: its hand moved more than 25 cm after %s"), After),
				 FVector::Dist(Before, Dressed.WhereItBelongs()) > 25.0);
		TestTrue(FString::Printf(TEXT("after %s the search finds the part where it is now"), After),
				 Dressed.FoundAt(Dressed.WhereItBelongs()));
		TestFalse(FString::Printf(TEXT("and nothing where it was before %s"), After), Dressed.FoundAt(Before));
	};

	FVector Before = Dressed.WhereItBelongs();
	TestTrue(TEXT("set-up: the pull moves it"), UCataclysmSkillEffects::ApplyPull(Dressed.Seeker, Creature, 500.0f));
	// THE RULES HAVE IT THERE AT ONCE, and the picture slides after: it is struck at its new place, and not where it is still drawn.
	TestTrue(TEXT("set-up: its hand is still drawn where it was before the pull"), FVector::Dist(Before, Dressed.WhereItIsDrawn()) < 5.0);
	IsHereNow(TEXT("a pull"), Before);
	const FVector Middle = Dressed.WhereItBelongs();
	TestTrue(TEXT("a ray down through its hand meets it where it is now"),
			 UCataclysmBodyParts::In(World)->FirstMetByRay(Middle + FVector(0.0, 0.0, 300.0), Middle - FVector(0.0, 0.0, 300.0)) == Creature);
	TestNull(TEXT("and one through the hand that is still drawn meets nobody"),
			 UCataclysmBodyParts::In(World)->FirstMetByRay(Before + FVector(0.0, 0.0, 300.0), Before - FVector(0.0, 0.0, 300.0)));

	Before = Dressed.WhereItBelongs();
	TestTrue(TEXT("set-up: it teleports"),
			 Creature->TeleportTo(Creature->GetActorLocation() + FVector(0.0f, 500.0f, 0.0f), Creature->GetActorRotation(),
								  /*bIsATest=*/false, /*bNoCheck=*/true));
	IsHereNow(TEXT("a teleport"), Before);

	Before = Dressed.WhereItBelongs();
	Creature->SetActorLocation(Creature->GetActorLocation() + FVector(0.0f, 0.0f, 45.0f));
	IsHereNow(TEXT("a step of 45 cm"), Before);

	Before = Dressed.WhereItBelongs();
	Creature->SetActorRotation(FRotator(0.0f, 90.0f, 0.0f));
	IsHereNow(TEXT("a turn"), Before);

	Before = Dressed.WhereItBelongs();
	Creature->SetActorScale3D(FVector(3.0f));
	TestTrue(TEXT("set-up: its hand moved out when it grew"), FVector::Dist(Before, Dressed.WhereItBelongs()) > 25.0);
	TestTrue(TEXT("grown to three times its size, it is found where its hand is now"),
			 Dressed.FoundAt(Dressed.WhereItBelongs()));

	Creature->SetActorEnableCollision(false);
	TestFalse(TEXT("with its collision off, as a dead one's is, it is not found"), Dressed.FoundAt(Dressed.WhereItBelongs()));
	Creature->SetActorEnableCollision(true);
	TestTrue(TEXT("and with it on it is"), Dressed.FoundAt(Dressed.WhereItBelongs()));

	const FVector LastPlace = Dressed.WhereItBelongs();
	TestTrue(TEXT("set-up: it is destroyed"), Creature->Destroy());
	TestFalse(TEXT("a destroyed one is not found"), Dressed.FoundAt(LastPlace));
	TestNull(TEXT("and it has signed out"), UCataclysmBodyParts::In(World)->ShapesOf(Creature));
	TestEqual(TEXT("set-up: all of this was one frame"), GFrameCounter, ThisFrame);
	return true;
}

/** A creature in a world that has not begun play is struck too, and a ray meets the nearer of two and stops at its end. */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartRayTest,
	"Cataclysm.BodyParts.ARayMeetsTheNearerCreatureAlsoBeforePlayBegins")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasNotBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FDressed Near(World);
	const FDressed Far(World, FVector(0.0f, 1000.0f, 0.0f));
	UCataclysmBodyParts* Parts = UCataclysmBodyParts::In(World);
	if (!TestNotNull(TEXT("set-up: this world has the list"), Parts) || !TestNotNull(TEXT("set-up: one"), Near.Body)
		|| !TestNotNull(TEXT("set-up: and another"), Far.Body))
	{
		return false;
	}
	TestTrue(TEXT("before play begins a part is touched"), Parts->Touches(Near.Creature, Near.WhereItBelongs(), 3.0f));

	// THROUGH THE SAME HAND OF BOTH, which stand in the same pose ten metres apart along the ray.
	const FVector Along(0.0f, 1.0f, 0.0f);
	const FVector From = Near.WhereItBelongs() - Along * 1000.0;
	TestTrue(TEXT("a ray through both meets the nearer"), Parts->FirstMetByRay(From, From + Along * 4000.0) == Near.Creature);
	TestTrue(TEXT("and from the other side the other"),
			 Parts->FirstMetByRay(From + Along * 4000.0, From) == Far.Creature);
	TestNull(TEXT("one that ends before it meets nobody"), Parts->FirstMetByRay(From, From + Along * 500.0));
	Near.Creature->SetActorEnableCollision(false);
	TestTrue(TEXT("with the nearer one's collision off it meets the farther"),
			 Parts->FirstMetByRay(From, From + Along * 4000.0) == Far.Creature);
	return true;
}

/**
 * What the mouse points at, a creature's part or a creature's capsule, is whichever its ray meets first: the display asks the
 * physics scene for the capsule and then `NearerOf` for the parts. The mouse itself needs a screen, so it is not checked.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartOrCapsuleTest,
	"Cataclysm.BodyParts.TheMousePointsAtThePartOrTheCapsuleThatIsNearer")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDressed Dressed(World);
	if (!Dressed.IsReady(*this))
	{
		return false;
	}
	UCataclysmBodyParts* Parts = UCataclysmBodyParts::In(World);

	// ONE THAT WEARS NOTHING, ten metres off on the ray through the other's hand: it has a capsule and no part. THE RAY GOES
	// PAST THE SIDE of the first one's own capsule, across the line from its middle to its hand.
	const FVector Hand = Dressed.WhereItBelongs();
	const FVector Out = (Hand - Dressed.Creature->GetActorLocation()).GetSafeNormal2D();
	const FVector Along(-Out.Y, Out.X, 0.0f);
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmEnemyCharacter* Bare =
		World->SpawnActor<ACataclysmEnemyCharacter>(Hand + Along * 1000.0, FRotator::ZeroRotator, Params);
	if (!TestNotNull(TEXT("set-up: another creature"), Bare))
	{
		return false;
	}
	Bare->GetMesh()->SetSkeletalMesh(nullptr);
	Bare->SetActorLocation(Hand + Along * 1000.0);

	const auto PointedAt = [&](const FVector& From, const FVector& Toward, float LengthCm, AActor*& OutCapsule)
	{
		FHitResult Capsule;
		World->LineTraceSingleByObjectType(Capsule, From, From + Toward * LengthCm, FCollisionObjectQueryParams(ECC_Pawn));
		OutCapsule = Capsule.GetActor();
		return Parts->NearerOf(Capsule, From, Toward, LengthCm);
	};
	AActor* Capsule = nullptr;
	const FVector Before = Hand - Along * 1000.0;
	const FVector Behind = Hand + Along * 2000.0;
	TestTrue(TEXT("a hand in front of a capsule is pointed at"), PointedAt(Before, Along, 4000.0f, Capsule) == Dressed.Creature);
	TestTrue(TEXT("set-up: though the scene met the capsule behind it"), Capsule == Bare);
	TestTrue(TEXT("a capsule in front of a hand is pointed at"), PointedAt(Behind, -Along, 4000.0f, Capsule) == Bare);
	TestTrue(TEXT("a hand with no capsule on the ray is pointed at"),
			 PointedAt(Before, Along, 1500.0f, Capsule) == Dressed.Creature && Capsule == nullptr);
	TestNull(TEXT("a ray that ends before both points at nothing"), PointedAt(Before, Along, 500.0f, Capsule));
	return true;
}

/**
 * A creature that is hidden and was never drawn is struck where its body is. The engine works out no pose for it, so it
 * stays in the last one it had; the physics scene had its parts in that pose too.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartHiddenTest,
	"Cataclysm.BodyParts.AHiddenCreatureIsStruckWhereItsBodyIs")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	const FDressed Dressed(World);
	if (!Dressed.IsReady(*this))
	{
		return false;
	}
	Dressed.Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
	Dressed.Creature->SetActorHiddenInGame(true);
	for (int32 Index = 0; Index < 3; ++Index)
	{
		TickOnce(World);
	}
	TestFalse(TEXT("set-up: it was not drawn"), Dressed.Body->bRecentlyRendered);
	const FVector Before = Dressed.WhereItBelongs();
	TestTrue(TEXT("hidden, it is struck at its hand"), Dressed.FoundAt(Before));
	Dressed.Creature->SetActorLocation(Dressed.Creature->GetActorLocation() + FVector(0.0f, 400.0f, 0.0f));
	TestTrue(TEXT("moved while it is hidden, it is struck where its hand is now"), Dressed.FoundAt(Dressed.WhereItBelongs()));
	TestFalse(TEXT("and not where it was"), Dressed.FoundAt(Before));
	return true;
}

/**
 * At the end of every frame a search finds the outermost part where the body has it. The creature falls and swings its
 * arms, so both its place and its pose change. HALFWAY ANOTHER CLIP BEGINS, because a pose changes most in that frame.
 */
CATACLYSM_BODY_PART_TEST(FCataclysmBodyPartEveryFrameTest,
	"Cataclysm.BodyParts.AfterEveryFrameASearchFindsThePartWhereTheBodyIs")
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	const FDressed Dressed(World);
	if (!Dressed.IsReady(*this))
	{
		return false;
	}
	UAnimSequence* Swings[2] = {};
	for (int32 Index = 0; Index < 2; ++Index)
	{
		const TCHAR* Name = ACataclysmPlayerCharacter::AttackAnimationNames[Index];
		const FString ClipPath =
			FString::Printf(TEXT("%s/%s.%s"), ACataclysmPlayerCharacter::AttackAnimationFolder, Name, Name);
		Swings[Index] = Cast<UAnimSequence>(FSoftObjectPath(ClipPath).TryLoad());
		if (!TestNotNull(TEXT("set-up: a swing of the mannequin"), Swings[Index]))
		{
			return false;
		}
	}
	FAssetCompilingManager::Get().FinishAllCompilation();
	Dressed.Body->PlayAnimation(Swings[0], /*bLooping=*/true);

	constexpr int32 Frames = 30;
	const FVector StartedAt = Dressed.Creature->GetActorLocation();
	const FVector HeldAt = Dressed.WhereItBelongs() - StartedAt;
	double SwungCm = 0.0;
	int32 Found = 0;
	for (int32 Index = 0; Index < Frames; ++Index)
	{
		if (Index == Frames / 2)
		{
			Dressed.Body->PlayAnimation(Swings[1], /*bLooping=*/true);
		}
		TickOnce(World);
		const FVector Part = Dressed.WhereItBelongs();
		SwungCm = FMath::Max(SwungCm, FVector::Dist(Part - Dressed.Creature->GetActorLocation(), HeldAt));
		Found += Dressed.FoundAt(Part) ? 1 : 0;
	}
	const double FellCm = StartedAt.Z - Dressed.Creature->GetActorLocation().Z;
	AddInfo(FString::Printf(TEXT("BODY PARTS: in %d frames it fell %.0f cm and its outermost part swung %.0f cm; found in %d"),
							Frames, FellCm, SwungCm, Found));

	TestTrue(TEXT("set-up: it fell more than half a metre"), FellCm > 50.0);
	TestTrue(TEXT("set-up: its outermost part swung more than 10 cm"), SwungCm > 10.0);
	TestEqual(TEXT("after every frame the search finds the part where it is"), Found, Frames);
	return true;
}

#undef CATACLYSM_BODY_PART_TEST

#endif // WITH_AUTOMATION_TESTS
