// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmTeams.h"
#include "Animation/AnimSequence.h"
#include "AssetCompilingManager.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ScopeExit.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"

/**
 * A character's body parts go to the physics scene once a frame, and a jump takes them along at once. Issue #3032.
 *
 * WHAT IS CHECKED is what a round area finds, because the body parts are in the scene for nothing else that a skill does:
 * the game's own search with a sphere of 3 cm, at the part that stands out farthest. THE WORLD'S PHYSICS STEPS HERE, as in
 * the game. Other tests' worlds do not step it, and there a character's parts are handed over after every move, as before.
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

	/** The game's world steps its physics every frame. A test world does so only when it is told to. */
	UWorld* MakeWorldWhosePhysicsSteps()
	{
		UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
		if (World)
		{
			World->bShouldSimulatePhysics = true;
		}
		return World;
	}

	/**
	 * A creature with real body parts, and another that looks for it with the game's own search. The parts are those of
	 * the mannequin, which is in git with its physics asset, so nothing here depends on the Paragon art.
	 */
	struct FDressed
	{
		ACataclysmEnemyCharacter* Creature = nullptr;
		ACataclysmEnemyCharacter* Seeker = nullptr;
		USkeletalMeshComponent* Body = nullptr;

		/** The part that stands out farthest from the creature's middle, and its own middle seen from its bone. */
		int32 OutermostBone = INDEX_NONE;
		FVector MiddleInBone = FVector::ZeroVector;

		explicit FDressed(UWorld* World)
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			Creature = World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
			Seeker = World->SpawnActor<ACataclysmEnemyCharacter>(FVector(0.0f, 0.0f, 10000.0f), FRotator::ZeroRotator, Params);
			USkeletalMesh* Model = Cast<USkeletalMesh>(FSoftObjectPath(ACataclysmPlayerCharacter::BodyMeshPath).TryLoad());
			if (!Creature || !Seeker || !Model)
			{
				return;
			}
			// THE EDITOR MAKES A MODEL READY IN THE BACKGROUND, and one that is not ready has no body parts.
			FAssetCompilingManager::Get().FinishAllCompilation();

			// THE SEEKER FINDS ONLY THE OTHER SIDE, and a small capsule leaves nothing but a part to be found at a hand.
			Creature->SetGenericTeamId(UCataclysmTeams::IdFor(ECataclysmTeam::Players));
			Creature->GetCapsuleComponent()->SetCapsuleSize(10.0f, 10.0f);
			Body = Creature->GetMesh();
			Body->SetSkeletalMesh(Model);

			// NOTHING IS DRAWN IN A TEST, so the bones are asked for in every frame by hand.
			Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
			Body->bEnableUpdateRateOptimizations = false;
			TickOnce(World);

			float Farthest = 0.0f;
			for (const FBodyInstance* Part : Body->Bodies)
			{
				if (!Part || !Part->IsValidBodyInstance() || Part->InstanceBoneIndex == INDEX_NONE)
				{
					continue;
				}
				const FVector Middle = Part->GetBodyBounds().GetCenter();
				const float Away = static_cast<float>(FVector::Dist2D(Middle, Creature->GetActorLocation()));
				if (Away > Farthest)
				{
					Farthest = Away;
					OutermostBone = Part->InstanceBoneIndex;
					MiddleInBone = Body->GetBoneTransform(OutermostBone).InverseTransformPosition(Middle);
				}
			}
		}

		/** Where the outermost part belongs now, from the pose and the place of the body. */
		FVector WhereItBelongs() const
		{
			return Body->GetBoneTransform(OutermostBone).TransformPosition(MiddleInBone);
		}

		/** Whether the search every round area uses finds the creature within 3 cm of a point. */
		bool FoundAt(const FVector& Where) const
		{
			return UCataclysmTargeting::FindEnemiesInSphere(Creature->GetWorld(), Seeker, Where, 3.0f).Contains(Creature);
		}

		/** How far the part that is farthest behind is, in the physics scene, from where the body has it. */
		float FarthestBehindCm() const
		{
			double Farthest = 0.0;
			for (const FBodyInstance* Part : Body->Bodies)
			{
				if (Part && Part->IsValidBodyInstance() && Part->InstanceBoneIndex != INDEX_NONE)
				{
					const FVector InTheScene =
						Part->GetUnrealWorldTransform(/*bWithProjection=*/true, /*bForceGlobalPose=*/true).GetLocation();
					Farthest = FMath::Max(Farthest,
						FVector::Dist(InTheScene, Body->GetBoneTransform(Part->InstanceBoneIndex).GetLocation()));
				}
			}
			return static_cast<float>(Farthest);
		}

		/** Move it as code outside its movement component does, without saying that it is a teleport. */
		void MoveBy(const FVector& Delta) const
		{
			Creature->SetActorLocation(Creature->GetActorLocation() + Delta);
		}

		/** The set-up every test here needs: a body with parts, and one of them found where the capsule is not. */
		bool IsReady(FAutomationTestBase& Test) const
		{
			if (!Test.TestNotNull(TEXT("set-up: a creature wearing the mannequin"), Body)
				|| !Test.TestTrue(TEXT("set-up: the mannequin has more than ten body parts"), Body->Bodies.Num() > 10)
				|| !Test.TestTrue(TEXT("set-up: one of them stands out"), OutermostBone != INDEX_NONE))
			{
				return false;
			}
			return Test.TestTrue(TEXT("set-up: it is more than 20 cm from the middle, so outside the capsule of 10 cm"),
								 FVector::Dist2D(WhereItBelongs(), Creature->GetActorLocation()) > 20.0)
				&& Test.TestTrue(TEXT("set-up: the search finds the creature at that part"), FoundAt(WhereItBelongs()))
				&& Test.TestFalse(TEXT("set-up: and not two metres above it"),
								  FoundAt(WhereItBelongs() + FVector(0.0f, 0.0f, 200.0f)));
		}
	};
}

/**
 * The deferral itself. A step in the part of a frame in which creatures walk leaves the parts where they were, and the
 * frame's physics step brings them along. Every kind of character has it: a creature, a minion and the player.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodyPartStepTest,
	"Cataclysm.BodyParts.AStepWaitsForThePhysicsStepOfTheFrame",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodyPartStepTest::RunTest(const FString&)
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = MakeWorldWhosePhysicsSteps();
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

	World->TickGroup = TG_PrePhysics;
	Dressed.MoveBy(FVector(45.0f, 0.0f, 0.0f));
	TestTrue(TEXT("after a step of 45 cm the body waits for the physics step"),
			 Dressed.Body->DeferredKinematicUpdateIndex != INDEX_NONE);
	TestEqual(TEXT("with its parts 45 cm behind"), Dressed.FarthestBehindCm(), 45.0f, 0.5f);

	TickOnce(World);
	TestTrue(TEXT("the physics step has taken it over"), Dressed.Body->DeferredKinematicUpdateIndex == INDEX_NONE);
	TestTrue(TEXT("and no part is behind"), Dressed.FarthestBehindCm() < 0.1f);
	TestTrue(TEXT("and the search finds the part where it is"), Dressed.FoundAt(Dressed.WhereItBelongs()));

	const ACataclysmMinion* Minion = World->SpawnActor<ACataclysmMinion>(FVector(5000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
	const ACataclysmPlayerCharacter* Player =
		World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0f, 5000.0f, 0.0f), FRotator::ZeroRotator);
	if (TestNotNull(TEXT("set-up: a minion"), Minion) && TestNotNull(TEXT("set-up: a player"), Player))
	{
		TestTrue(TEXT("a minion's parts wait too"), Minion->GetMesh()->bDeferKinematicBoneUpdate);
		TestTrue(TEXT("and the player's"), Player->GetMesh()->bDeferKinematicBoneUpdate);
	}

	// THE SWITCH OF THE MEASURING RUN, which goes out of the code together with this check when the run is made.
	IConsoleVariable* Switch = IConsoleManager::Get().FindConsoleVariable(TEXT("Cataclysm.BodyPartsOnceAFrame"));
	if (TestNotNull(TEXT("set-up: the switch"), Switch))
	{
		ON_SCOPE_EXIT { Switch->Set(1, ECVF_SetByConsole); };
		Switch->Set(0, ECVF_SetByConsole);
		const ACataclysmEnemyCharacter* Without =
			World->SpawnActor<ACataclysmEnemyCharacter>(FVector(-5000.0f, 0.0f, 0.0f), FRotator::ZeroRotator);
		if (TestNotNull(TEXT("set-up: a creature made while the switch is off"), Without))
		{
			TestFalse(TEXT("its parts do not wait"), Without->GetMesh()->bDeferKinematicBoneUpdate);
		}
	}

	UWorld* Unstepped = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world that does not step its physics"), Unstepped))
	{
		return false;
	}
	ON_SCOPE_EXIT { Unstepped->DestroyWorld(false); };
	const ACataclysmEnemyCharacter* There =
		Unstepped->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (TestNotNull(TEXT("set-up: a creature in it"), There))
	{
		TestFalse(TEXT("nobody's parts wait there, because the step would never come"),
				  There->GetMesh()->bDeferKinematicBoneUpdate);
	}
	return true;
}

/**
 * What must not change: at the end of every frame, a search finds each part where the body is. The creature falls, which
 * its movement component does in every frame, and swings its arms, so both its place and its pose change. HALFWAY ANOTHER CLIP
 * BEGINS, because a pose changes most in the frame in which one does.
 *
 * IT NEEDS `tick.AnimationDelaysEndGroup=0` in `game/Config/DefaultEngine.ini`. Without that line the engine may finish a pose
 * after the physics step, and the parts are in the pose of the frame before.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodyPartEveryFrameTest,
	"Cataclysm.BodyParts.AfterEveryFrameASearchFindsThePartWhereTheBodyIs",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodyPartEveryFrameTest::RunTest(const FString&)
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = MakeWorldWhosePhysicsSteps();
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
	float BehindCm = 0.0f;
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
		BehindCm = FMath::Max(BehindCm, Dressed.FarthestBehindCm());
		Found += Dressed.FoundAt(Part) ? 1 : 0;
	}
	const double FellCm = StartedAt.Z - Dressed.Creature->GetActorLocation().Z;
	AddInfo(FString::Printf(TEXT("BODY PARTS: in %d frames it fell %.0f cm and its outermost part swung %.0f cm; found in %d ")
							TEXT("of them, and at most %.3f cm behind"), Frames, FellCm, SwungCm, Found, BehindCm));

	TestTrue(TEXT("set-up: it fell more than half a metre"), FellCm > 50.0);
	TestTrue(TEXT("set-up: its outermost part swung more than 10 cm"), SwungCm > 10.0);
	TestEqual(TEXT("after every frame the search finds the part where it is"), Found, Frames);
	TestTrue(TEXT("and no part is behind"), BehindCm < 0.1f);
	return true;
}

/**
 * The exception. A move of more than `BodyPartsMayLagCm` is handed over at once, in the part of a frame in which steps wait,
 * whether or not the code that moves the character calls it a teleport. Short steps that add up are handed over too.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodyPartJumpTest,
	"Cataclysm.BodyParts.AJumpTakesThePartsAlongAtOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodyPartJumpTest::RunTest(const FString&)
{
	using namespace CataclysmBodyPartTest;

	UWorld* World = MakeWorldWhosePhysicsSteps();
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

	World->TickGroup = TG_PrePhysics;
	const FVector BeforeThePlainMove = Dressed.WhereItBelongs();
	Dressed.MoveBy(FVector(500.0f, 0.0f, 0.0f));
	TestTrue(TEXT("after a plain move of 5 m the search finds the part where it is now"),
			 Dressed.FoundAt(Dressed.WhereItBelongs()));
	TestFalse(TEXT("and nothing where it was"), Dressed.FoundAt(BeforeThePlainMove));

	const FVector BeforeTheTeleport = Dressed.WhereItBelongs();
	TestTrue(TEXT("set-up: it teleports"),
			 Dressed.Creature->TeleportTo(Dressed.Creature->GetActorLocation() + FVector(0.0f, 500.0f, 0.0f),
										  Dressed.Creature->GetActorRotation(), /*bIsATest=*/false, /*bNoCheck=*/true));
	TestTrue(TEXT("after a teleport too"), Dressed.FoundAt(Dressed.WhereItBelongs()));
	TestFalse(TEXT("and nothing where it was then"), Dressed.FoundAt(BeforeTheTeleport));

	float BehindCm = 0.0f;
	for (int32 Index = 0; Index < 10; ++Index)
	{
		Dressed.MoveBy(FVector(45.0f, 0.0f, 0.0f));
		BehindCm = FMath::Max(BehindCm, Dressed.FarthestBehindCm());
	}
	TestTrue(TEXT("ten steps of 45 cm without a physics step never leave a part more than half a metre behind"),
			 BehindCm <= ACataclysmCharacterBase::BodyPartsMayLagCm);
	TestTrue(TEXT("and a single one does wait"), BehindCm > 40.0f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
