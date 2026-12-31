// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmCharacterLook.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmPlayerFigure.h"
#include "Character/CataclysmPlayerHandsAnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/BodyInstance.h"
#include "Player/CataclysmPlayerState.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/SoftObjectPath.h"

/**
 * The player's body as it dies. In the film of 2026-12-31 a man and a woman of our own bodies folded forward as they died and stood
 * so, hips at standing height, until they came back (the coordinator: "NOBODY FALLS WHEN DYING").
 *
 * WHAT THESE GUARD. That a dead body keeps nothing of how it stood and reaches for no weapon; and that a body of our own has its
 * pelvis where the grey figure has its own at the end of every death clip, with the hands' Blueprint and without it, so that the
 * way down a clip has is taken over whole.
 *
 * WHAT THEY MEASURE AND DO NOT JUDGE. Where the pelvis and the highest bone of the grey figure are over a death clip: the lines
 * that begin with `DEATHFALL|`. A clip that ends with the hips at standing height does so on every body, and no figure repairs it.
 *
 * AND THAT THE DEAD BODY LIES: let fall as its clip ends (`ACataclysmPlayerCharacter::LetTheBodyFall`), it is on a floor of the
 * game's kind with nothing of it higher than 45 cm and nothing of it under the floor, and when the character comes back the body
 * is out of the physics scene, hangs where it hung, and every mesh of the figure follows it as before.
 *
 * WHAT THEY DO NOT COVER. Anything a person can see. Without the files of `/Game/PlayerBodies` (git ignores them) only the grey
 * figure is measured, and the tests say that they skipped the rest.
 */
namespace CataclysmPlayerDeathFallTest
{
	/** How far the pelvis of a body of our own may be from the grey figure's at a clip's end, in the body's own centimetres. */
	constexpr float PelvisWithinCm = 8.0f;
	/** A body lies when none of its bones is higher than this over its feet. */
	constexpr float LiesUnderCm = 45.0f;

	inline ACataclysmPlayerCharacter* SpawnPlayer(UWorld* World)
	{
		ACataclysmPlayerState* State = World->SpawnActor<ACataclysmPlayerState>();
		ACataclysmPlayerCharacter* Actor = World->SpawnActor<ACataclysmPlayerCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
		if (State && Actor)
		{
			Actor->SetPlayerState(State);
			Actor->OnRep_PlayerState();
			return Actor;
		}
		return nullptr;
	}

	/** A body that is nobody's: one skeletal mesh on an actor of its own. */
	inline USkeletalMeshComponent* StandABody(UWorld* World)
	{
		AActor* const Stand = World->SpawnActor<AActor>();
		if (!Stand)
		{
			return nullptr;
		}
		USkeletalMeshComponent* const Body = NewObject<USkeletalMeshComponent>(Stand);
		Stand->SetRootComponent(Body);
		Body->RegisterComponent();
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Body->bEnableUpdateRateOptimizations = false;
		return Body;
	}

	/** The body as `Clip` has it at `Seconds`, with whatever comes after the clip on that body. */
	inline void PoseAt(USkeletalMeshComponent& Body, UAnimSequence& Clip, const float Seconds)
	{
		Body.SetAnimationMode(EAnimationMode::AnimationSingleNode);
		Body.SetAnimation(&Clip);
		Body.SetPosition(Seconds, /*bFireNotifies=*/false);
		Body.TickAnimation(0.0f, /*bNeedsValidRootMotion=*/false);
		Body.RefreshBoneTransforms(nullptr);
	}

	/** The height of a bone over the body's feet, in the body's own centimetres: its model stands with its soles at nought. */
	inline float HeightOf(const USkeletalMeshComponent& Body, const TCHAR* Bone)
	{
		const int32 Index = Body.GetBoneIndex(FName(Bone));
		return Body.GetComponentSpaceTransforms().IsValidIndex(Index) ? static_cast<float>(Body.GetComponentSpaceTransforms()[Index].GetLocation().Z) : -1.0f;
	}

	/** The highest bone that is part of the body: not the root, and none of the bones that only say where a hand or a foot reaches. */
	inline float Highest(const USkeletalMeshComponent& Body, FName& OutBone)
	{
		float Top = -1.0f;
		const TArray<FTransform>& Bones = Body.GetComponentSpaceTransforms();
		for (int32 Index = 0; Index < Bones.Num(); ++Index)
		{
			const FString Name = Body.GetBoneName(Index).ToString();
			if (Name == TEXT("root") || Name.StartsWith(TEXT("ik_")) || Name == TEXT("interaction") || Name == TEXT("center_of_mass"))
			{
				continue;
			}
			if (static_cast<float>(Bones[Index].GetLocation().Z) > Top)
			{
				Top = static_cast<float>(Bones[Index].GetLocation().Z);
				OutBone = Body.GetBoneName(Index);
			}
		}
		return Top;
	}
}

#define CATACLYSM_DEATH_FALL_TEST(TestClass, TestName) \
	IMPLEMENT_SIMPLE_AUTOMATION_TEST(TestClass, TestName, EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter) \
	bool TestClass::RunTest(const FString& Parameters)

CATACLYSM_DEATH_FALL_TEST(FCataclysmDeadBodyHasNoStanceTest, "Cataclysm.PlayerDeath.ADeadBodyKeepsNothingOfItsStanceAndReachesForNoWeapon")
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	ACataclysmPlayerCharacter* Player = CataclysmPlayerDeathFallTest::SpawnPlayer(World);
	ACataclysmPlayerState* State = Player ? Player->GetPlayerState<ACataclysmPlayerState>() : nullptr;
	USkeletalMeshComponent* Body = Player ? Player->GetMesh() : nullptr;
	if (TestNotNull(TEXT("a player with a body"), Body) && TestNotNull(TEXT("and a state"), State))
	{
		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: a dead body's stance and reach were not checked"));
		}
		else
		{
			// A HEAVY, STRONG WOMAN: every turn of the stance is there, her own and the one that keeps the arms out of the trunk.
			FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
			Look.Weight = 1.0f;
			Look.Muscle = 1.0f;
			State->SetLook(Look);
			Player->WearLook();
			const auto Hands = [Body]() { return Cast<UCataclysmPlayerHandsAnimInstance>(Body->GetPostProcessInstance()); };
			const auto Stance = [](const UCataclysmPlayerHandsAnimInstance& Of)
			{
				return TArray<FRotator>{Of.ShoulderLeft, Of.ShoulderRight, Of.ArmLeft, Of.ArmRight, Of.LegLeft, Of.LegRight, Of.FootLeft, Of.FootRight};
			};
			if (TestNotNull(TEXT("she has the hands' Blueprint after her movement"), Hands()))
			{
				Body->TickAnimation(1.0f, false);
				TestFalse(TEXT("alive she stands as a woman: her shoulders are lowered"), Hands()->ShoulderLeft.IsNearlyZero(0.1));
				TestFalse(TEXT("her arms are turned"), Hands()->ArmLeft.IsNearlyZero(0.1));
				TestFalse(TEXT("and her feet stand nearer"), Hands()->LegLeft.IsNearlyZero(0.1));

				Player->HandleDeath();
				TestTrue(TEXT("she is dead"), UCataclysmSkillEffects::IsDead(Player));
				if (TestNotNull(TEXT("the dead body still has the hands' Blueprint, for its fingers and its arms' lengths"), Hands()))
				{
					// A MOVEMENT FOR BOTH HANDS THAT WAS STILL RUNNING AS SHE DIED, or one something asks for afterwards.
					CataclysmPlayerFigure::MovesWithBothHands(*Body, 2.0f);
					Body->TickAnimation(1.0f, false);
					for (const FRotator& Turn : Stance(*Hands()))
					{
						TestTrue(TEXT("dead, no bone is turned for a stance"), Turn.IsNearlyZero(0.01));
					}
					TestEqual(TEXT("and the left hand is brought to no weapon"), Hands()->BothHands, 0.0f);
				}

				Player->Revive();
				if (TestNotNull(TEXT("back again she has the hands' Blueprint"), Hands()))
				{
					Body->TickAnimation(1.0f, false);
					TestFalse(TEXT("and stands as a woman again: shoulders"), Hands()->ShoulderLeft.IsNearlyZero(0.1));
					TestFalse(TEXT("arms"), Hands()->ArmLeft.IsNearlyZero(0.1));
					TestFalse(TEXT("and feet"), Hands()->LegLeft.IsNearlyZero(0.1));
				}
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_DEATH_FALL_TEST(FCataclysmDeathClipPelvisTest, "Cataclysm.PlayerDeath.ABodyOfOurOwnHasItsPelvisWhereTheGreyFigureHasItInEveryDeathClip")
{
	using namespace CataclysmPlayerDeathFallTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	TArray<TObjectPtr<UAnimSequence>> Clips;
	TestEqual(TEXT("the six death clips load"), ACataclysmPlayerCharacter::LoadTheMannequinsDeathClips(Clips), 6);
	USkeletalMesh* const GreyMesh = Cast<USkeletalMesh>(FSoftObjectPath(ACataclysmPlayerCharacter::BodyMeshPath).TryLoad());
	USkeletalMeshComponent* const Grey = StandABody(World);
	if (TestNotNull(TEXT("the grey figure's mesh"), GreyMesh) && TestNotNull(TEXT("a body"), Grey))
	{
		Grey->SetSkeletalMeshAsset(GreyMesh);

		// THE GREY FIGURE, WHICH NOTHING OF OURS TOUCHES: where its pelvis is over each clip, and what is highest at the end.
		TMap<FName, float> GreysPelvisAtTheEnd;
		int32 Lying = 0;
		for (const TObjectPtr<UAnimSequence>& Clip : Clips)
		{
			if (!Clip)
			{
				continue;
			}
			const float Lasts = Clip->GetPlayLength();
			FString Over;
			for (const float Part : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f})
			{
				PoseAt(*Grey, *Clip, Lasts * Part);
				Over += FString::Printf(TEXT(" %.1f"), HeightOf(*Grey, TEXT("pelvis")));
			}
			FName Bone;
			const float Top = Highest(*Grey, Bone);
			GreysPelvisAtTheEnd.Add(Clip->GetFName(), HeightOf(*Grey, TEXT("pelvis")));
			Lying += Top <= LiesUnderCm ? 1 : 0;
			const FString Line = FString::Printf(TEXT("DEATHFALL|grey|%s|%.2f s|pelvis at 0, 25, 50, 75, 100 %%:%s cm|highest at the end: %s at %.1f cm|%s"),
												 *Clip->GetName(), Lasts, *Over, *Bone.ToString(), Top, Top <= LiesUnderCm ? TEXT("LIES") : TEXT("DOES NOT LIE"));
			AddInfo(Line);
			UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
		}
		const FString Sum = FString::Printf(TEXT("DEATHFALL|grey|%d of %d death clips end with every bone under %.0f cm"), Lying, Clips.Num(), LiesUnderCm);
		AddInfo(Sum);
		UE_LOG(LogTemp, Display, TEXT("%s"), *Sum);

		if (!CataclysmPlayerFigure::HasOwnBodies())
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: only the grey figure's pelvis was measured"));
		}
		else
		{
			// EVERY FIGURE OF OUR OWN, each sex's every face, with the hands' Blueprint as the game has it and without it.
			for (const bool bWoman : {false, true})
			{
				for (const FCataclysmLookChoice& Face : CataclysmCharacterLook::Faces(bWoman))
				{
					FCataclysmCharacterLook Look = FCataclysmCharacterLook::DefaultFor(bWoman);
					Look.Face = FName(Face.Name);
					USkeletalMeshComponent* const Own = StandABody(World);
					if (!TestNotNull(TEXT("a body"), Own))
					{
						continue;
					}
					CataclysmPlayerFigure::Dress(*Own->GetOwner(), *Own, Look);
					float Worst = 0.0f, WorstWithout = 0.0f, WorstTop = 0.0f;
					FString WorstClip;
					for (const TObjectPtr<UAnimSequence>& Clip : Clips)
					{
						if (!Clip)
						{
							continue;
						}
						const float GreyHas = GreysPelvisAtTheEnd.FindRef(Clip->GetFName());
						Own->SetDisablePostProcessBlueprint(false);
						PoseAt(*Own, *Clip, Clip->GetPlayLength());
						const float With = HeightOf(*Own, TEXT("pelvis"));
						FName Bone;
						WorstTop = FMath::Max(WorstTop, Highest(*Own, Bone));
						Own->SetDisablePostProcessBlueprint(true);
						PoseAt(*Own, *Clip, Clip->GetPlayLength());
						const float Without = HeightOf(*Own, TEXT("pelvis"));
						if (FMath::Abs(With - GreyHas) >= Worst)
						{
							Worst = FMath::Abs(With - GreyHas);
							WorstClip = Clip->GetName();
						}
						WorstWithout = FMath::Max(WorstWithout, FMath::Abs(With - Without));
						TestTrue(FString::Printf(TEXT("%s, %s: the pelvis is at %.1f cm and the grey figure's at %.1f, within %.0f"), Face.Name, *Clip->GetName(), With, GreyHas,
												 PelvisWithinCm),
								 FMath::Abs(With - GreyHas) <= PelvisWithinCm);
						TestTrue(FString::Printf(TEXT("%s, %s: the hands' Blueprint does not move the pelvis (%.1f cm with it, %.1f without)"), Face.Name, *Clip->GetName(), With,
												 Without),
								 FMath::Abs(With - Without) <= 0.5f);
					}
					const FString Line = FString::Printf(
						TEXT("DEATHFALL|%s|scale %.3f|pelvis at most %.1f cm from the grey figure's (%s)|at most %.1f cm between with and without the hands' Blueprint|highest bone at a clip's end %.1f cm"),
						Face.Name, CataclysmPlayerFigure::ScaleOf(*Own), Worst, *WorstClip, WorstWithout, WorstTop);
					AddInfo(Line);
					UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
					Own->GetOwner()->Destroy();
				}
			}
		}
	}
	World->DestroyWorld(false);
	return true;
}

CATACLYSM_DEATH_FALL_TEST(FCataclysmDeadBodyLiesTest, "Cataclysm.PlayerDeath.TheDeadBodyLiesOnTheFloorAndIsTheCharactersAgainWhenItComesBack")
{
	using namespace CataclysmPlayerDeathFallTest;
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("a world"), World))
	{
		return false;
	}
	// AS IN THE WORLDS OF THE GAME. In an editor `UWorld::CreateWorld`, which makes this one, has every mesh given bodies for traces
	// even when it collides with nothing (`UPrimitiveComponent::ShouldCreatePhysicsState`); a map that is loaded and the finished
	// game do not. Without this line a living figure has its 22 bodies here and none in play. 2026-12-31.
	World->bEnableTraceCollision = false;
	// AND ITS PHYSICS IS STEPPED, as a map's is. `CreateWorld` switches that off, and the step ran here through the flag above alone: either
	// of the two has it run (`UWorld::SetupPhysicsTickFunctions`, `PhysLevel.cpp` line 149). Without it no part follows its clip and none
	// falls: on 2026-12-31 the three bodies stood 155 to 163 cm high here, 2.7 s after a death that a film showed lying down.
	World->bShouldSimulatePhysics = true;

	// A FLOOR OF THE GAME'S KIND: the cube every floor is made of, of the profile every floor has, 60 m wide, its top at nought.
	AStaticMeshActor* const Floor = World->SpawnActor<AStaticMeshActor>(FVector(0.0f, 0.0f, -50.0f), FRotator::ZeroRotator);
	UStaticMesh* const Cube = Cast<UStaticMesh>(FSoftObjectPath(ACataclysmDungeonFloor::BlockMeshPath).TryLoad());
	if (TestNotNull(TEXT("a floor"), Floor) && TestNotNull(TEXT("the floors' cube"), Cube))
	{
		Floor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
		Floor->GetStaticMeshComponent()->SetStaticMesh(Cube);
		Floor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Floor->GetStaticMeshComponent()->SetCollisionProfileName(TEXT("BlockAll"));
		Floor->SetActorScale3D(FVector(60.0f, 60.0f, 1.0f));

		// THE GREY FIGURE, and where the files are a man and a woman of our own, ten metres apart.
		TArray<TPair<FString, ACataclysmPlayerCharacter*>> People;
		const auto Stand = [World, &People](const TCHAR* const Who, const float AtY, const FCataclysmCharacterLook* const Look)
		{
			ACataclysmPlayerState* const State = World->SpawnActor<ACataclysmPlayerState>();
			ACataclysmPlayerCharacter* const Actor = World->SpawnActor<ACataclysmPlayerCharacter>(FVector(0.0f, AtY, 100.0f), FRotator::ZeroRotator);
			if (State && Actor)
			{
				Actor->SetPlayerState(State);
				Actor->OnRep_PlayerState();
				if (Look)
				{
					State->SetLook(*Look);
					Actor->WearLook();
				}
				// A BODY NOBODY SEES IS STILL POSED, so that what follows it here is where it is in play.
				Actor->GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
				People.Emplace(Who, Actor);
			}
		};
		Stand(TEXT("the grey figure"), 0.0f, nullptr);
		const FCataclysmCharacterLook Man = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/false);
		const FCataclysmCharacterLook Woman = FCataclysmCharacterLook::DefaultFor(/*bWoman=*/true);
		if (CataclysmPlayerFigure::HasOwnBodies())
		{
			Stand(TEXT("a man of our own"), 1000.0f, &Man);
			Stand(TEXT("a woman of our own"), -1000.0f, &Woman);
		}
		else
		{
			CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the files of /Game/PlayerBodies are not on this machine: only the grey figure was let fall"));
		}
		const auto Frames = [World](const int32 Count)
		{
			for (int32 Frame = 0; Frame < Count; ++Frame)
			{
				++GFrameCounter;
				World->Tick(LEVELTICK_All, 1.0f / 60.0f);
			}
		};
		// THEY COME TO STAND ON THE FLOOR FIRST.
		Frames(20);
		TestTrue(TEXT("set-up: this world steps its physics"), World->EndPhysicsTickFunction.IsTickFunctionRegistered());
		TArray<FTransform> Hung;
		for (const TPair<FString, ACataclysmPlayerCharacter*>& One : People)
		{
			USkeletalMeshComponent* const Body = One.Value->GetMesh();
			Hung.Add(Body->GetRelativeTransform());
			TestEqual(*FString::Printf(TEXT("%s, alive: its mesh has no body in the physics scene"), *One.Key), Body->Bodies.Num(), 0);
			One.Value->HandleDeath();
			TestTrue(*FString::Printf(TEXT("%s is dead"), *One.Key), UCataclysmSkillEffects::IsDead(One.Value));
			TestFalse(*FString::Printf(TEXT("%s has not fallen while its clip plays"), *One.Key), One.Value->HasItsBodyFallen());
			TestTrue(*FString::Printf(TEXT("%s: its parts are in the scene and follow the clip, so that it falls with the clip's speed"), *One.Key),
					 Body->Bodies.Num() > 0 && !Body->IsSimulatingPhysics());
		}
		// THE CLIP, AND THEN A SECOND AND A HALF TO COME TO REST: a character comes back after three.
		Frames(160);
		for (const TPair<FString, ACataclysmPlayerCharacter*>& One : People)
		{
			USkeletalMeshComponent* const Body = One.Value->GetMesh();
			if (!TestTrue(*FString::Printf(TEXT("%s was let fall when its clip ended"), *One.Key), One.Value->HasItsBodyFallen() && Body->Bodies.Num() > 0))
			{
				continue;
			}
			float Top = -UE_BIG_NUMBER, Lowest = UE_BIG_NUMBER, Farthest = 0.0f;
			for (const FBodyInstance* const Part : Body->Bodies)
			{
				if (Part && Part->IsValidBodyInstance())
				{
					const FVector At = Part->GetUnrealWorldTransform().GetLocation();
					Top = FMath::Max(Top, static_cast<float>(At.Z));
					Lowest = FMath::Min(Lowest, static_cast<float>(At.Z));
					Farthest = FMath::Max(Farthest, static_cast<float>(FVector::Dist2D(At, One.Value->GetActorLocation())));
				}
			}
			const FString Line = FString::Printf(TEXT("DEATHFALL|%s|lies: its highest part %.1f cm over the floor, its lowest %.1f, its farthest %.0f cm from where it died"), *One.Key, Top,
												 Lowest, Farthest);
			AddInfo(Line);
			UE_LOG(LogTemp, Display, TEXT("%s"), *Line);
			TestTrue(*FString::Printf(TEXT("%s lies: nothing of it is over %.0f cm (the highest is at %.1f)"), *One.Key, LiesUnderCm, Top), Top <= LiesUnderCm);
			TestTrue(*FString::Printf(TEXT("%s lies on the floor and not under it (the lowest is at %.1f cm)"), *One.Key, Lowest), Lowest >= -5.0f);
			TestTrue(*FString::Printf(TEXT("%s lies near where it died (%.0f cm)"), *One.Key, Farthest), Farthest <= 400.0f);
		}
		for (int32 Index = 0; Index < People.Num(); ++Index)
		{
			ACataclysmPlayerCharacter* const Player = People[Index].Value;
			const FString& Who = People[Index].Key;
			USkeletalMeshComponent* const Body = Player->GetMesh();
			Player->Revive();
			TestFalse(*FString::Printf(TEXT("%s, back: the body lies no more"), *Who), Player->HasItsBodyFallen());
			TestFalse(*FString::Printf(TEXT("%s, back: the engine's physics does not move it"), *Who), Body->IsSimulatingPhysics());
			TestEqual(*FString::Printf(TEXT("%s, back: its mesh has no body in the physics scene"), *Who), Body->Bodies.Num(), 0);
			TestTrue(*FString::Printf(TEXT("%s, back: its mesh collides with nothing"), *Who), Body->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
			TestTrue(*FString::Printf(TEXT("%s, back: the body hangs on its capsule where it hung"), *Who), Body->GetRelativeTransform().Equals(Hung[Index], 0.01));
			for (const USkeletalMeshComponent* const Part : CataclysmPlayerFigure::Meshes(*Player, *Body))
			{
				if (Part != Body)
				{
					TestTrue(*FString::Printf(TEXT("%s, back: %s follows the body"), *Who, *Part->GetName()), Part->LeaderPoseComponent.Get() == Body);
				}
			}
		}
		Frames(30);
		for (const TPair<FString, ACataclysmPlayerCharacter*>& One : People)
		{
			const float Pelvis = HeightOf(*One.Value->GetMesh(), TEXT("pelvis"));
			TestTrue(*FString::Printf(TEXT("%s stands again: its pelvis is %.1f cm over its feet"), *One.Key, Pelvis), Pelvis > 70.0f);
		}
	}
	World->DestroyWorld(false);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
