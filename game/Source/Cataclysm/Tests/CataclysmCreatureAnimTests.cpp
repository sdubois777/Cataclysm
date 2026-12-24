// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AnimationRuntime.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Character/CataclysmAbyssalWardenCharacter.h"
#include "Character/CataclysmCorruptedSentinelCharacter.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Character/CataclysmGatekeeperCharacter.h"
#include "Character/CataclysmHellhoundCharacter.h"
#include "Character/CataclysmImpCharacter.h"
#include "Character/CataclysmSuccubusCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/EngineTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "UObject/SoftObjectPath.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"

/**
 * Additive clips played over a pose, not on the reference pose. Issue #2976.
 *
 * WHAT WAS WRONG. Every Paragon pack's hit reactions are ADDITIVE clips, and creatures with no animation Blueprint
 * played them with `PlayAnimation`, in single-node mode, which resets the mesh to its reference pose and adds the clip
 * to that (UE 5.8 AnimSingleNodeInstanceProxy.cpp lines 331-350). `UCataclysmCreatureAnimInstance` plays them into a
 * slot over the creature's loop instead, and its static functions refuse an additive clip in single-node mode.
 *
 * THE ART. The Imp's bodies and movements are our own, with hit reactions that are whole poses; the additive clips are the
 * Paragon packs', which are gitignored and exist only in the main checkout, and here the Abyssal Warden's stand for them.
 * Without its files a test reports its skipped half and checks only what needs no clip.
 *
 * NOT COMPILED AND NOT RUN BY THE SESSION THAT WROTE IT.
 */
namespace CataclysmCreatureAnimTest
{
	template <typename TCreature>
	TCreature* SpawnDressed(UWorld* World, const FVector& Where)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TCreature* Made = World->SpawnActor<TCreature>(TCreature::StaticClass(), Where, FRotator::ZeroRotator, Params);
		if (Made)
		{
			Made->ResolveBody(/*bIncludeAnimation=*/true);
		}
		return Made;
	}

	/** A bare skeletal mesh in single-node mode, wearing `Body`: the way every creature played its clips before. */
	USkeletalMeshComponent* MakeSingleNodeMesh(UWorld* World, USkeletalMesh* Body)
	{
		AActor* Holder = World->SpawnActor<AActor>();
		if (!Holder)
		{
			return nullptr;
		}
		USkeletalMeshComponent* Mesh = NewObject<USkeletalMeshComponent>(Holder);
		Holder->SetRootComponent(Mesh);
		Mesh->RegisterComponent();
		Mesh->SetSkeletalMesh(Body);
		Mesh->SetAnimationMode(EAnimationMode::AnimationSingleNode);
		return Mesh;
	}

	/** The animation updated and the pose evaluated at once: no tick function, so no parallel evaluation. */
	void Advance(USkeletalMeshComponent* Mesh, const float Seconds)
	{
		constexpr float Step = 0.05f;
		for (float Done = 0.0f; Done < Seconds - KINDA_SMALL_NUMBER; Done += Step)
		{
			Mesh->TickAnimation(Step, /*bNeedsValidRootMotion=*/false);
			Mesh->RefreshBoneTransforms(nullptr);
		}
	}

	/** Every bone's location in component space. */
	TArray<FVector> BoneLocations(const USkeletalMeshComponent* Mesh)
	{
		TArray<FVector> Out;
		for (const FTransform& Bone : Mesh->GetComponentSpaceTransforms())
		{
			Out.Add(Bone.GetLocation());
		}
		return Out;
	}

	/** The reference pose's bone locations in component space, worked out from the mesh's own skeleton. */
	TArray<FVector> ReferenceLocations(const USkeletalMesh* Body)
	{
		const FReferenceSkeleton& Skeleton = Body->GetRefSkeleton();
		TArray<FTransform> ComponentSpace;
		FAnimationRuntime::FillUpComponentSpaceTransforms(Skeleton, Skeleton.GetRefBonePose(), ComponentSpace);
		TArray<FVector> Out;
		for (const FTransform& Bone : ComponentSpace)
		{
			Out.Add(Bone.GetLocation());
		}
		return Out;
	}

	/** The mean distance between two poses' bones, in cm; -1 when they do not have the same bones. */
	float MeanDistance(const TArray<FVector>& A, const TArray<FVector>& B)
	{
		if (A.Num() == 0 || A.Num() != B.Num())
		{
			return -1.0f;
		}
		double Sum = 0.0;
		for (int32 Index = 0; Index < A.Num(); ++Index)
		{
			Sum += FVector::Dist(A[Index], B[Index]);
		}
		return static_cast<float>(Sum / A.Num());
	}
}

/**
 * The guard. In single-node mode an additive clip is refused, as a loop or a one-shot; on the instance it plays into the
 * slot. CONTROL: the Warden's hit reaction is additive and its idle is not. Without the art, only what needs no clip:
 * nothing plays on a null mesh or a null clip, and the instance is not put on a mesh with no skeletal mesh asset.
 * Prints "ADDITIVE GUARD".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureAnimGuardTest,
	"Cataclysm.CreatureAnim.AnAdditiveClipIsRefusedInSingleNodeAndPlaysIntoTheSlotOnTheInstance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureAnimGuardTest::RunTest(const FString&)
{
	using namespace CataclysmCreatureAnimTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// WHAT NEEDS NO CLIP.
	USkeletalMeshComponent* Bare = MakeSingleNodeMesh(World, nullptr);
	TestNotNull(TEXT("set-up: a bare mesh"), Bare);
	TestNull(TEXT("the instance is not put on a mesh with no skeletal mesh asset"),
			 UCataclysmCreatureAnimInstance::UseOn(Bare));
	TestFalse(TEXT("nothing loops on a null mesh"), UCataclysmCreatureAnimInstance::PlayLoop(nullptr, nullptr, true));
	TestEqual(TEXT("nothing plays once on a null clip"), UCataclysmCreatureAnimInstance::PlayOneShot(Bare, nullptr), 0.0f);

	ACataclysmAbyssalWardenCharacter* Warden = SpawnDressed<ACataclysmAbyssalWardenCharacter>(World, FVector::ZeroVector);
	USkeletalMesh* Body = Warden && Warden->GetMesh() ? Warden->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	UAnimSequence* HitReact =
		Warden && Warden->HitReactionAnimations.IsValidIndex(0) ? Warden->HitReactionAnimations[0].Get() : nullptr;
	if (!Body || !HitReact || !Warden->IdleAnimation)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Grux pack is not present, so there is no additive clip: whether one is refused in "
				 "single-node mode and played into the slot on the instance was NOT checked."));
		return true;
	}

	USkeletalMeshComponent* SingleNode = MakeSingleNodeMesh(World, Body);
	if (!TestNotNull(TEXT("set-up: a single-node mesh wearing the Warden's body"), SingleNode))
	{
		return false;
	}

	const int32 RefusedBefore = UCataclysmCreatureAnimInstance::AdditiveClipsRefused;
	const float SingleNodeOneShot = UCataclysmCreatureAnimInstance::PlayOneShot(SingleNode, HitReact);
	const bool bSingleNodeLoop = UCataclysmCreatureAnimInstance::PlayLoop(SingleNode, HitReact, /*bLooping=*/true);
	const int32 Refused = UCataclysmCreatureAnimInstance::AdditiveClipsRefused - RefusedBefore;

	UCataclysmCreatureAnimInstance* Instance = UCataclysmCreatureAnimInstance::On(Warden->GetMesh());
	const float InstanceOneShot = Instance ? UCataclysmCreatureAnimInstance::PlayOneShot(Warden->GetMesh(), HitReact) : 0.0f;
	const bool bInSlot = Instance && Instance->IsPlayingSlotAnimation(HitReact, UCataclysmCreatureAnimInstance::SlotName);

	AddInfo(FString::Printf(TEXT("ADDITIVE GUARD: %s additive %s, idle additive %s; single-node one-shot %.3f s, loop %s, "
								 "refused %d; the Warden on the instance %s, one-shot %.3f s, in the slot %s"),
							*HitReact->GetName(), HitReact->IsValidAdditive() ? TEXT("yes") : TEXT("NO"),
							Warden->IdleAnimation->IsValidAdditive() ? TEXT("YES") : TEXT("no"), SingleNodeOneShot,
							bSingleNodeLoop ? TEXT("PLAYED") : TEXT("refused"), Refused,
							Instance ? TEXT("yes") : TEXT("NO"), InstanceOneShot, bInSlot ? TEXT("yes") : TEXT("NO")));

	TestTrue(TEXT("CONTROL: the Warden's hit reaction is an additive clip"), HitReact->IsValidAdditive());
	TestFalse(TEXT("CONTROL: its idle is not"), Warden->IdleAnimation->IsValidAdditive());
	TestEqual(TEXT("in single-node mode the additive clip is refused as a one-shot"), SingleNodeOneShot, 0.0f);
	TestFalse(TEXT("and as a loop"), bSingleNodeLoop);
	TestEqual(TEXT("and both refusals are counted"), Refused, 2);
	TestNotNull(TEXT("the Warden plays on the instance"), Instance);
	TestTrue(TEXT("where the additive clip plays, for its length"), InstanceOneShot > 0.0f);
	TestTrue(TEXT("into the slot"), bInSlot);
	return true;
}

/**
 * The proof. A hit reaction played on the instance is added to the Warden's idle; played in single-node mode, the way it
 * was, it is added to the reference pose. Measured as each pose's mean bone distance, in component space, from the idle
 * at the same moment and from the reference pose.
 *
 * CONTROL: the single-node flinch is nearer the reference pose than the idle, which is the fault the engine's warning
 * describes. THE FIX: the instance's flinch is nearer the idle than the reference pose, and is not the idle itself (the
 * clip was added). Without the art, nothing to measure. Prints "FLINCH POSE".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureAnimPoseTest,
	"Cataclysm.CreatureAnim.AFlinchIsAddedToTheLoopAndNotToTheReferencePose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureAnimPoseTest::RunTest(const FString&)
{
	using namespace CataclysmCreatureAnimTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// TWO WARDENS, ONE ONLY IDLING AND ONE FLINCHING OVER THE SAME IDLE, so the two poses are of the same moment.
	ACataclysmAbyssalWardenCharacter* Idling = SpawnDressed<ACataclysmAbyssalWardenCharacter>(World, FVector::ZeroVector);
	ACataclysmAbyssalWardenCharacter* Flinching = SpawnDressed<ACataclysmAbyssalWardenCharacter>(World, FVector(500.0f, 0.0f, 0.0f));
	USkeletalMesh* Body = Idling && Idling->GetMesh() ? Idling->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	UAnimSequence* HitReact = Flinching && Flinching->HitReactionAnimations.IsValidIndex(0)
		? Flinching->HitReactionAnimations[0].Get()
		: nullptr;
	if (!Body || !HitReact || !Idling->IdleAnimation)
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Paragon Grux pack is not present, so there is no pose to measure: whether a flinch is added to "
				 "the idle rather than to the reference pose was NOT checked."));
		return true;
	}
	USkeletalMeshComponent* IdleMesh = Idling->GetMesh();
	USkeletalMeshComponent* FlinchMesh = Flinching->GetMesh();
	USkeletalMeshComponent* SingleNode = MakeSingleNodeMesh(World, Body);
	if (!TestNotNull(TEXT("set-up: the Warden plays on the instance"), UCataclysmCreatureAnimInstance::On(IdleMesh))
		|| !TestNotNull(TEXT("set-up: and so does the second"), UCataclysmCreatureAnimInstance::On(FlinchMesh))
		|| !TestNotNull(TEXT("set-up: a single-node mesh wearing the Warden's body"), SingleNode))
	{
		return false;
	}

	// BOTH IDLE; THE SECOND FLINCHES WITH NO BLEND IN, so the clip is fully on when the poses are read.
	UCataclysmCreatureAnimInstance::PlayLoop(IdleMesh, Idling->IdleAnimation, /*bLooping=*/true);
	UCataclysmCreatureAnimInstance::PlayLoop(FlinchMesh, Flinching->IdleAnimation, /*bLooping=*/true);
	Advance(IdleMesh, 0.1f);
	Advance(FlinchMesh, 0.1f);
	const float Played = UCataclysmCreatureAnimInstance::PlayOneShot(FlinchMesh, HitReact, /*PlayRate=*/1.0f,
																	/*BlendInSeconds=*/0.0f);

	// THE WAY IT WAS: the same clip in single-node mode, called directly, as the creatures did. This test file is the
	// one place outside the helper where that call is allowed, because it is the control.
	SingleNode->PlayAnimation(HitReact, /*bLooping=*/false);

	// A THIRD OF THE CLIP IN, where a hit reaction is near its largest.
	const float Into = FMath::Clamp(HitReact->GetPlayLength() / 3.0f, 0.05f, 0.5f);
	Advance(IdleMesh, Into);
	Advance(FlinchMesh, Into);
	Advance(SingleNode, Into);

	const TArray<FVector> Idle = BoneLocations(IdleMesh);
	const TArray<FVector> Flinch = BoneLocations(FlinchMesh);
	const TArray<FVector> OnReference = BoneLocations(SingleNode);
	const TArray<FVector> Reference = ReferenceLocations(Body);

	const float IdleFromReference = MeanDistance(Idle, Reference);
	const float OldFromReference = MeanDistance(OnReference, Reference);
	const float OldFromIdle = MeanDistance(OnReference, Idle);
	const float NewFromReference = MeanDistance(Flinch, Reference);
	const float NewFromIdle = MeanDistance(Flinch, Idle);

	AddInfo(FString::Printf(TEXT("FLINCH POSE: %s, %d bones, read %.2f s into the clip (it plays %.3f s on the instance); "
								 "mean bone distance, cm: the idle from the reference pose %.2f; SINGLE-NODE flinch from the "
								 "reference pose %.2f, from the idle %.2f; INSTANCE flinch from the reference pose %.2f, "
								 "from the idle %.2f"),
							*HitReact->GetName(), Idle.Num(), Into, Played, IdleFromReference, OldFromReference,
							OldFromIdle, NewFromReference, NewFromIdle));

	if (!TestTrue(TEXT("set-up: every pose has the same bones"),
				  IdleFromReference >= 0.0f && OldFromReference >= 0.0f && NewFromIdle >= 0.0f)
		|| !TestTrue(TEXT("set-up: the flinch played on the instance"), Played > 0.0f)
		|| !TestTrue(TEXT("set-up: the idle is not the reference pose, so the two can be told apart"),
					 IdleFromReference > 1.0f))
	{
		return false;
	}
	TestTrue(TEXT("CONTROL: in single-node mode the flinch is nearer the reference pose than the idle"),
			 OldFromReference < OldFromIdle);
	TestTrue(TEXT("on the instance the flinch is nearer the idle than the reference pose"), NewFromIdle < NewFromReference);
	TestTrue(TEXT("and it is not the idle itself: the clip was added"), NewFromIdle > 0.1f);
	return true;
}

/**
 * The Imp's death on the instance: its death clip is played once and held, not looped, and the pose it holds is the
 * clip's last pose, not the idle and not the reference pose. The death clip went through `PlayLoop` for every creature in
 * this change, and the Imp is the one creature whose death now plays on the instance.
 *
 * THE CLIP'S POSE is the same clip on a single-node mesh, which plays a full-pose clip correctly, advanced as far: the
 * control the instance's pose is compared with. The idle is a second Imp, idling. Without the art, nothing plays. Prints
 * "IMP DEATH".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureAnimDeathTest,
	"Cataclysm.CreatureAnim.TheImpsDeathClipPlaysOnceAndHoldsItsLastPose",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureAnimDeathTest::RunTest(const FString&)
{
	using namespace CataclysmCreatureAnimTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmImpCharacter* Dying = SpawnDressed<ACataclysmImpCharacter>(World, FVector::ZeroVector);
	ACataclysmImpCharacter* Idling = SpawnDressed<ACataclysmImpCharacter>(World, FVector(500.0f, 0.0f, 0.0f));
	USkeletalMesh* Body = Dying && Dying->GetMesh() ? Dying->GetMesh()->GetSkeletalMeshAsset() : nullptr;
	if (!Body || !Dying->IdleAnimation || Dying->DeathAnimations.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this,
			TEXT("the Imp's bodies are not present, so it has no death clip: whether it plays once and holds "
				 "its last pose on the instance was NOT checked."));
		return true;
	}
	USkeletalMeshComponent* DyingMesh = Dying->GetMesh();
	USkeletalMeshComponent* IdleMesh = Idling->GetMesh();
	UCataclysmCreatureAnimInstance* Instance = UCataclysmCreatureAnimInstance::On(DyingMesh);
	if (!TestNotNull(TEXT("set-up: the Imp plays on the instance"), Instance))
	{
		return false;
	}

	// BOTH IDLE FIRST, as a creature stands before it dies.
	UCataclysmCreatureAnimInstance::PlayLoop(DyingMesh, Dying->IdleAnimation, /*bLooping=*/true);
	UCataclysmCreatureAnimInstance::PlayLoop(IdleMesh, Idling->IdleAnimation, /*bLooping=*/true);
	Advance(DyingMesh, 0.1f);
	Advance(IdleMesh, 0.1f);

	Dying->HandleDeath();
	UAnimSequence* Clip = Dying->DiedWith.Get();
	if (!TestNotNull(TEXT("set-up: it died with a clip"), Clip))
	{
		return false;
	}
	const float Length = Clip->GetPlayLength();

	// THE SAME CLIP IN SINGLE-NODE MODE, which shows a full-pose clip correctly: the pose to compare with. The one other
	// direct call in this file, for the same reason as the control above.
	USkeletalMeshComponent* SingleNode = MakeSingleNodeMesh(World, Body);
	if (!TestNotNull(TEXT("set-up: a single-node mesh wearing the Imp's body"), SingleNode))
	{
		return false;
	}
	SingleNode->PlayAnimation(Clip, /*bLooping=*/false);

	// PAST ITS END, by half a second: a held clip stays on its last frame, a looping one would have started again.
	const float Past = Length + 0.5f;
	Advance(DyingMesh, Past);
	Advance(SingleNode, Past);
	Advance(IdleMesh, Past);

	const TArray<FVector> Died = BoneLocations(DyingMesh);
	const TArray<FVector> ClipPose = BoneLocations(SingleNode);
	const TArray<FVector> Idle = BoneLocations(IdleMesh);
	const TArray<FVector> Reference = ReferenceLocations(Body);
	const float FromClip = MeanDistance(Died, ClipPose);
	const float FromIdle = MeanDistance(Died, Idle);
	const float FromReference = MeanDistance(Died, Reference);

	AddInfo(FString::Printf(TEXT("IMP DEATH: %s, %.3f s; the instance's clip %s, looping %s, time %.3f s after %.3f s; mean "
								 "bone distance, cm, from the clip's own held pose %.2f, from the idle %.2f, from the "
								 "reference pose %.2f"),
							*Clip->GetName(), Length,
							Instance->GetLoopClip() ? *Instance->GetLoopClip()->GetName() : TEXT("none"),
							Instance->IsLoopLooping() ? TEXT("YES") : TEXT("no"), Instance->GetLoopTimeSeconds(), Past,
							FromClip, FromIdle, FromReference));

	TestTrue(TEXT("CONTROL: the clip is one of the Imp's death clips"), Dying->DeathAnimations.Contains(Clip));
	TestTrue(TEXT("the death clip is the pose under the slot"), Instance->GetLoopClip() == Clip);
	TestFalse(TEXT("played once, not looped"), Instance->IsLoopLooping());
	TestEqual(TEXT("and held at its end, half a second after it"), Instance->GetLoopTimeSeconds(), Length, 0.05f);
	if (!TestTrue(TEXT("set-up: every pose has the same bones"), FromClip >= 0.0f && FromIdle >= 0.0f))
	{
		return false;
	}
	TestTrue(TEXT("the pose it holds is the clip's own last pose"), FromClip < 0.5f);
	TestTrue(TEXT("not the idle"), FromIdle > 1.0f);
	TestTrue(TEXT("and not the reference pose"), FromReference > 1.0f);
	return true;
}

namespace CataclysmCreatureAnimTest
{
	/** One creature of slice 2: what was found, for the line the test prints. */
	struct FCreatureFlinch
	{
		bool bHasArt = false;
		bool bOnInstance = false;
		bool bHitReactAdditive = false;
		float FlinchSeconds = 0.0f;
		bool bInSlot = false;
		float FromIdle = -1.0f;
		float FromReference = -1.0f;
		FString Clip;
	};

	/**
	 * Two of `TCreature`, one idling and one flinching over the same idle, read a third of the way into the flinch, as
	 * the pose test above reads them. Nothing measured without the art.
	 */
	template <typename TCreature>
	FCreatureFlinch MeasureAFlinch(UWorld* World, const FVector& Where)
	{
		FCreatureFlinch Out;
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		TCreature* Idling = World->SpawnActor<TCreature>(TCreature::StaticClass(), Where, FRotator::ZeroRotator, Params);
		TCreature* Flinching = World->SpawnActor<TCreature>(TCreature::StaticClass(), Where + FVector(500.0f, 0.0f, 0.0f),
															FRotator::ZeroRotator, Params);
		if (!Idling || !Flinching)
		{
			return Out;
		}
		Idling->ResolveBody(/*bIncludeAnimation=*/true);
		Flinching->ResolveBody(/*bIncludeAnimation=*/true);
		USkeletalMesh* Body = Idling->GetMesh() ? Idling->GetMesh()->GetSkeletalMeshAsset() : nullptr;
		UAnimSequence* HitReact = Flinching->HitReactionAnimations.IsValidIndex(0)
			? Flinching->HitReactionAnimations[0].Get()
			: nullptr;
		if (!Body || !HitReact || !Idling->IdleAnimation)
		{
			return Out;
		}
		Out.bHasArt = true;
		Out.Clip = HitReact->GetName();
		Out.bHitReactAdditive = HitReact->IsValidAdditive();

		USkeletalMeshComponent* IdleMesh = Idling->GetMesh();
		USkeletalMeshComponent* FlinchMesh = Flinching->GetMesh();
		UCataclysmCreatureAnimInstance* Instance = UCataclysmCreatureAnimInstance::On(FlinchMesh);
		Out.bOnInstance = Instance && UCataclysmCreatureAnimInstance::On(IdleMesh);
		if (!Out.bOnInstance)
		{
			return Out;
		}

		UCataclysmCreatureAnimInstance::PlayLoop(IdleMesh, Idling->IdleAnimation, /*bLooping=*/true);
		UCataclysmCreatureAnimInstance::PlayLoop(FlinchMesh, Flinching->IdleAnimation, /*bLooping=*/true);
		Advance(IdleMesh, 0.1f);
		Advance(FlinchMesh, 0.1f);
		Out.FlinchSeconds = UCataclysmCreatureAnimInstance::PlayOneShot(FlinchMesh, HitReact, /*PlayRate=*/1.0f,
																		/*BlendInSeconds=*/0.0f);
		Out.bInSlot = Instance->IsPlayingSlotAnimation(HitReact, UCataclysmCreatureAnimInstance::SlotName);

		const float Into = FMath::Clamp(HitReact->GetPlayLength() / 3.0f, 0.05f, 0.5f);
		Advance(IdleMesh, Into);
		Advance(FlinchMesh, Into);
		const TArray<FVector> Idle = BoneLocations(IdleMesh);
		const TArray<FVector> Flinch = BoneLocations(FlinchMesh);
		Out.FromIdle = MeanDistance(Flinch, Idle);
		Out.FromReference = MeanDistance(Flinch, ReferenceLocations(Body));
		return Out;
	}
}

/**
 * Slice 2 of issue #2976: the Corrupted Sentinel, the Hellhound, the Abyssal Warden, the Gatekeeper and the Succubus play
 * on the instance, and each one's hit reaction, an additive clip, is added to its idle and not to the reference pose.
 * Measured as the pose test above measures it. Also: the Sentinel's planted shot, an additive clip, plays into the slot;
 * and the Hellhound idles on a full-pose clip. A creature whose pack is absent is named in the skipped half. Prints
 * "SLICE 2 FLINCHES".
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureAnimSlice2Test,
	"Cataclysm.CreatureAnim.EveryOtherCreatureFlinchesOverItsIdleOnTheInstance",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureAnimSlice2Test::RunTest(const FString&)
{
	using namespace CataclysmCreatureAnimTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	struct FRow
	{
		const TCHAR* Name;
		FCreatureFlinch Found;
	};
	TArray<FRow> Rows;
	Rows.Add({TEXT("the Corrupted Sentinel"), MeasureAFlinch<ACataclysmCorruptedSentinelCharacter>(World, FVector(0.0f, 0.0f, 0.0f))});
	Rows.Add({TEXT("the Hellhound"), MeasureAFlinch<ACataclysmHellhoundCharacter>(World, FVector(0.0f, 2000.0f, 0.0f))});
	Rows.Add({TEXT("the Abyssal Warden"), MeasureAFlinch<ACataclysmAbyssalWardenCharacter>(World, FVector(0.0f, 4000.0f, 0.0f))});
	Rows.Add({TEXT("the Gatekeeper"), MeasureAFlinch<ACataclysmGatekeeperCharacter>(World, FVector(0.0f, 6000.0f, 0.0f))});
	Rows.Add({TEXT("the Succubus"), MeasureAFlinch<ACataclysmSuccubusCharacter>(World, FVector(0.0f, 8000.0f, 0.0f))});

	TArray<FString> Absent;
	for (const FRow& Row : Rows)
	{
		const FCreatureFlinch& F = Row.Found;
		if (!F.bHasArt)
		{
			Absent.Add(Row.Name);
			continue;
		}
		AddInfo(FString::Printf(TEXT("SLICE 2 FLINCHES: %s, %s additive %s; on the instance %s; one-shot %.3f s, in the "
									 "slot %s; mean bone distance, cm, from its idle %.2f, from the reference pose %.2f"),
								Row.Name, *F.Clip, F.bHitReactAdditive ? TEXT("yes") : TEXT("NO"),
								F.bOnInstance ? TEXT("yes") : TEXT("NO"), F.FlinchSeconds,
								F.bInSlot ? TEXT("yes") : TEXT("NO"), F.FromIdle, F.FromReference));
		TestTrue(*FString::Printf(TEXT("CONTROL: %s's hit reaction is an additive clip"), Row.Name), F.bHitReactAdditive);
		if (!TestTrue(*FString::Printf(TEXT("%s plays on the instance"), Row.Name), F.bOnInstance))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s's flinch plays, into the slot"), Row.Name), F.FlinchSeconds > 0.0f && F.bInSlot);
		TestTrue(*FString::Printf(TEXT("%s's flinch is nearer its idle than the reference pose"), Row.Name),
				 F.FromIdle >= 0.0f && F.FromIdle < F.FromReference);
		TestTrue(*FString::Printf(TEXT("%s's flinch is added: it is not the idle itself"), Row.Name), F.FromIdle > 0.1f);
	}

	// THE SENTINEL'S PLANTED SHOT, AN ADDITIVE CLIP, INTO THE SLOT OVER ITS ROOTED POSE.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACataclysmCorruptedSentinelCharacter* Sentinel = World->SpawnActor<ACataclysmCorruptedSentinelCharacter>(
		ACataclysmCorruptedSentinelCharacter::StaticClass(), FVector(4000.0f, 0.0f, 0.0f), FRotator::ZeroRotator, Params);
	if (Sentinel)
	{
		Sentinel->ResolveBody(/*bIncludeAnimation=*/true);
	}
	UAnimSequence* Shot = Sentinel && Sentinel->FireAnimations.IsValidIndex(0) ? Sentinel->FireAnimations[0].Get() : nullptr;
	if (Shot)
	{
		Sentinel->UpdateLoopingAnimation();
		const float Seconds = UCataclysmCreatureAnimInstance::PlayOneShot(Sentinel->GetMesh(), Shot);
		const UCataclysmCreatureAnimInstance* Instance = UCataclysmCreatureAnimInstance::On(Sentinel->GetMesh());
		AddInfo(FString::Printf(TEXT("SLICE 2 SHOT: %s additive %s, %.3f s, in the slot %s"), *Shot->GetName(),
								Shot->IsValidAdditive() ? TEXT("yes") : TEXT("NO"), Seconds,
								Instance && Instance->IsPlayingSlotAnimation(Shot, UCataclysmCreatureAnimInstance::SlotName)
									? TEXT("yes") : TEXT("NO")));
		TestTrue(TEXT("CONTROL: the Sentinel's planted shot is an additive clip"), Shot->IsValidAdditive());
		TestTrue(TEXT("and plays into the slot over its rooted pose"),
				 Seconds > 0.0f && Instance && Instance->IsPlayingSlotAnimation(Shot, UCataclysmCreatureAnimInstance::SlotName));
	}

	// THE HELLHOUND'S IDLE, A FULL POSE, AS THE LOOP UNDER THE SLOT.
	ACataclysmHellhoundCharacter* Hound = World->SpawnActor<ACataclysmHellhoundCharacter>(
		ACataclysmHellhoundCharacter::StaticClass(), FVector(4000.0f, 2000.0f, 0.0f), FRotator::ZeroRotator, Params);
	if (Hound)
	{
		Hound->ResolveBody(/*bIncludeAnimation=*/true);
	}
	if (Hound && Hound->IdleAnimation)
	{
		Hound->UpdateLoopingAnimation();
		const UCataclysmCreatureAnimInstance* Instance = UCataclysmCreatureAnimInstance::On(Hound->GetMesh());
		AddInfo(FString::Printf(TEXT("SLICE 2 HOUND IDLE: %s additive %s; the loop under the slot %s"),
								*Hound->IdleAnimation->GetName(),
								Hound->IdleAnimation->IsValidAdditive() ? TEXT("YES") : TEXT("no"),
								Instance && Instance->GetLoopClip() ? *Instance->GetLoopClip()->GetName() : TEXT("none")));
		TestFalse(TEXT("the Hellhound's idle is a full-pose clip"), Hound->IdleAnimation->IsValidAdditive());
		TestTrue(TEXT("and is the loop under the slot"), Instance && Instance->GetLoopClip() == Hound->IdleAnimation);
		TestTrue(TEXT("and loops"), Instance && Instance->IsLoopLooping());

		// THE IDLE CHANGED WHAT THE PLAYER SEES, SO IT IS MEASURED, as the coordinating session asked on 2026-11-28:
		// `IggyScorch_Idle_HS` replaced the additive `IggyScorch_Idle`, whose reference sequence is `Idle_Pose`. Its
		// length, and its mean bone distance, a second in, from `Idle_Pose` and from the reference pose. Recorded and
		// not judged: whether the idle looks right is the owner's call in the packaged game.
		UAnimSequence* IdlePose = Cast<UAnimSequence>(FSoftObjectPath(
			TEXT("/Game/ParagonIggyScorch/Characters/Heroes/IggyScorch/Animations/Idle_Pose.Idle_Pose")).TryLoad());
		USkeletalMesh* HoundBody = Hound->GetMesh()->GetSkeletalMeshAsset();
		USkeletalMeshComponent* PoseMesh = IdlePose && HoundBody ? MakeSingleNodeMesh(World, HoundBody) : nullptr;
		if (PoseMesh)
		{
			// THE REFERENCE SEQUENCE IN SINGLE-NODE MODE, which shows a full-pose clip correctly: the comparison only.
			PoseMesh->PlayAnimation(IdlePose, /*bLooping=*/true);
			Advance(Hound->GetMesh(), 1.0f);
			Advance(PoseMesh, 1.0f);
			const TArray<FVector> HoundIdle = BoneLocations(Hound->GetMesh());
			AddInfo(FString::Printf(TEXT("SLICE 2 HOUND IDLE MEASURED: %s, %.4f s long, looping %s; a second in, mean bone "
										 "distance from Idle_Pose (the additive's reference sequence) %.2f cm, from the "
										 "reference pose %.2f cm"),
									*Hound->IdleAnimation->GetName(), Hound->IdleAnimation->GetPlayLength(),
									Instance && Instance->IsLoopLooping() ? TEXT("yes") : TEXT("NO"),
									MeanDistance(HoundIdle, BoneLocations(PoseMesh)),
									MeanDistance(HoundIdle, ReferenceLocations(HoundBody))));
		}
		else
		{
			AddInfo(TEXT("SLICE 2 HOUND IDLE MEASURED: Idle_Pose did not load, so the distance from it was not measured."));
		}
	}

	if (!Absent.IsEmpty() || !Shot || !(Hound && Hound->IdleAnimation))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(
			TEXT("the packs of %s are not present%s%s, so for those nothing was played or measured."),
			Absent.IsEmpty() ? TEXT("no creature measured") : *FString::Join(Absent, TEXT(", ")),
			Shot ? TEXT("") : TEXT("; the Sentinel's shot was not checked"),
			Hound && Hound->IdleAnimation ? TEXT("") : TEXT("; the Hellhound's idle was not checked")));
	}
	return true;
}

/**
 * A creature that is not drawn advances its animation in one frame out of four, by the time of all four, and a drawn one
 * every frame however small it is on the screen. Issue #3032.
 *
 * NO CLIP IS NEEDED: the engine decides which frames advance a body before it looks at any clip, and this asks that
 * decision. WHETHER THE BODY IS DRAWN IS SAID BY HAND, since nothing is drawn in a test. What it looks like in play is
 * not checked here.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmCreatureAnimHiddenRateTest,
	"Cataclysm.CreatureAnim.ACreatureThatIsNotDrawnAdvancesOneFrameInFourAndLosesNoTime",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmCreatureAnimHiddenRateTest::RunTest(const FString&)
{
	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	ACataclysmEnemyCharacter* Creature =
		World->SpawnActor<ACataclysmEnemyCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	USkeletalMeshComponent* Mesh = Creature ? Creature->GetMesh() : nullptr;
	if (!TestNotNull(TEXT("set-up: a creature's body"), Mesh)
		|| !TestTrue(TEXT("set-up: the engine made its rates when the body registered"), Mesh->AnimUpdateRateParams != nullptr))
	{
		return false;
	}

	// ONE FRAME AFTER ANOTHER, asking the engine's own rule: how many of them advance the body, and by how much time.
	constexpr float Frame = 1.0f / 60.0f;
	struct FAdvanced
	{
		int32 Frames = 0;
		float Seconds = 0.0f;
	};
	const auto Play = [&](int32 HowMany, bool bDrawn)
	{
		FAdvanced Advanced;
		for (int32 Index = 0; Index < HowMany; ++Index)
		{
			++GFrameCounter;
			Mesh->bRecentlyRendered = bDrawn;
			Mesh->USkinnedMeshComponent::TickPose(Frame, /*bNeedsValidRootMotion=*/false);
			if (!Mesh->AnimUpdateRateParams->ShouldSkipUpdate())
			{
				++Advanced.Frames;
				Advanced.Seconds += Frame + Mesh->AnimUpdateRateParams->GetTimeAdjustment();
			}
		}
		return Advanced;
	};

	constexpr int32 Every = ACataclysmEnemyCharacter::HiddenAnimationEveryNthFrame;
	TestEqual(TEXT("the figure is four"), Every, 4);

	// NOT DRAWN, for ten times four frames.
	const FAdvanced Hidden = Play(10 * Every, /*bDrawn=*/false);
	TestEqual(TEXT("not drawn, it advances in ten of forty frames"), Hidden.Frames, 10);

	// THEN DRAWN, AND AS SMALL AS THE ENGINE CAN CALL IT: its own rule would advance so small a body one frame in three.
	Mesh->MaxDistanceFactor = 0.01f;
	const FAdvanced First = Play(1, /*bDrawn=*/true);
	TestEqual(TEXT("the first frame it is drawn in advances it"), First.Frames, 1);
	TestEqual(TEXT("and by then no time of the forty-one frames is lost"), Hidden.Seconds + First.Seconds, 41.0f * Frame,
			  0.001f);
	const FAdvanced Drawn = Play(12, /*bDrawn=*/true);
	TestEqual(TEXT("drawn, it advances in every frame"), Drawn.Frames, 12);
	TestEqual(TEXT("by one frame's time each"), Drawn.Seconds, 12.0f * Frame, 0.001f);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
