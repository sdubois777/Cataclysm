// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmDeathLooks.h"
#include "AbilitySystem/CataclysmMinionBodies.h"
#include "AbilitySystem/CataclysmSkillEffects.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Character/CataclysmCreatureAnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GameplayTagContainer.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestWorld.h"

/** In CataclysmSkillVisuals.cpp, for no other caller. */
namespace CataclysmSkillVisualsFile
{
	void EndWithWhatKeepsIt(UObject& Shown, UWorld& World, const AActor& User, AActor& Struck, FName SkillRow, TConstArrayView<FGameplayTag> KeptBy,
							float AtMostSeconds, TFunction<void()> End);
}

/**
 * WHAT A SERVANT PLAYS IN THE PACKAGED GAME. That holds each clip only packed. Until 2026-12-24 the servants' bodies asked for the unpacked
 * clip, which only an editor holds, and the packaged game stopped as soon as one put its body on. They play the packed clip everywhere now.
 * Here every bone of the body is compared with the packed clip, which it must show. How far that is from the clip as it was made is only
 * reported: up to 6 cm in the Husk's quickest movements on 2026-12-24, 0.01 cm in the calm ones, and why is not known yet.
 */
namespace CataclysmServantsInAPackageTest
{
	/** How far a body may be from the packed clip. */
	constexpr double MostCm = 0.1;
	constexpr double MostDegrees = 0.1;

	/** The farthest two poses were from each other, and where. */
	struct FOff
	{
		double Cm = 0.0;
		double Degrees = 0.0;
		FString Where;

		void Look(const FTransform& One, const FTransform& Other, FName Bone, double Seconds)
		{
			const double Off = FVector::Dist(One.GetLocation(), Other.GetLocation());
			const double Turned = FMath::RadiansToDegrees(One.GetRotation().GetNormalized().AngularDistance(Other.GetRotation().GetNormalized()));
			if (Off > Cm || Turned > Degrees)
			{
				Where = FString::Printf(TEXT("%s at %.2f s"), *Bone.ToString(), Seconds);
			}
			Cm = FMath::Max(Cm, Off);
			Degrees = FMath::Max(Degrees, Turned);
		}
		FString Said() const { return FString::Printf(TEXT("%.3f cm and %.3f degrees off at most (%s)"), Cm, Degrees, *Where); }
	};

	/** Where the clip, as it was made or packed, has each bone of the mesh's skeleton, in the space of the mesh. */
	TArray<FTransform> InTheClip(const USkeletalMesh& Mesh, const UAnimSequence& Clip, double Seconds, bool bAsMade)
	{
		const FReferenceSkeleton& Bones = Mesh.GetRefSkeleton();
		const FReferenceSkeleton& InClip = Clip.GetSkeleton()->GetReferenceSkeleton();
		TArray<FTransform> There = Bones.GetRefBonePose();
		for (int32 Bone = 0; Bone < There.Num(); ++Bone)
		{
			const FName Name = Bones.GetBoneName(Bone);
			if (const int32 Own = InClip.FindBoneIndex(Name); Own != INDEX_NONE && Clip.GetDataModel()->IsValidBoneTrackName(Name))
			{
				Clip.GetBoneTransform(There[Bone], FSkeletonPoseBoneIndex(Own), FAnimExtractContext(Seconds), /*bUseRawData=*/bAsMade);
			}
			if (const int32 Above = Bones.GetParentIndex(Bone); Above != INDEX_NONE)
			{
				There[Bone] = There[Bone] * There[Above];
			}
		}
		return There;
	}

	TArray<FTransform> AtRest(const USkeletalMesh& Mesh)
	{
		TArray<FTransform> There = Mesh.GetRefSkeleton().GetRefBonePose();
		for (int32 Bone = 0; Bone < There.Num(); ++Bone)
		{
			if (const int32 Above = Mesh.GetRefSkeleton().GetParentIndex(Bone); Above != INDEX_NONE)
			{
				There[Bone] = There[Bone] * There[Above];
			}
		}
		return There;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmServantsInAPackageTest,
	"Cataclysm.ServantsInAPackage.EveryClipOfThemIsSeenAsItWasMade",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmServantsInAPackageTest::RunTest(const FString&)
{
	using namespace CataclysmServantsInAPackageTest;
	using Anim = UCataclysmCreatureAnimInstance;
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	AActor* const Owner = World->SpawnActor<AActor>();

	int32 Looked = 0;
	int32 WithAWeaponsBone = 0;
	TSet<FString> Seen;
	for (const FCataclysmMinionBody* const Body : FCataclysmMinionBodies::All())
	{
		const USkeletalMesh* const Mesh = Body->Skeletal ? LoadObject<USkeletalMesh>(nullptr, Body->Skeletal) : nullptr;
		if (!Mesh || Seen.Contains(Body->Skeletal))
		{
			continue;
		}
		Seen.Add(Body->Skeletal);
		const FReferenceSkeleton& Bones = Mesh->GetRefSkeleton();
		const int32 Hand = Bones.FindBoneIndex(Anim::HandBone);
		const int32 Weapon = Bones.FindBoneIndex(Anim::WeaponBone);
		// THE IMPS HAVE NONE: they carry nothing.
		const bool bHasAWeaponsBone = Hand != INDEX_NONE && Weapon != INDEX_NONE;
		WithAWeaponsBone += bHasAWeaponsBone ? 1 : 0;
		for (int32 Bone = bHasAWeaponsBone ? Weapon : INDEX_NONE; Bone != INDEX_NONE; Bone = Bones.GetParentIndex(Bone))
		{
			const int32 InSkeleton = Mesh->GetSkeleton()->GetReferenceSkeleton().FindBoneIndex(Bones.GetBoneName(Bone));
			TestTrue(FString::Printf(TEXT("**THE SKELETON OF %s TAKES THE PLACE OF %s OUT OF A CLIP**"), *Mesh->GetName(), *Bones.GetBoneName(Bone).ToString()),
					 Mesh->GetSkeleton()->GetBoneTranslationRetargetingMode(InSkeleton) == EBoneTranslationRetargetingMode::Animation);
		}
		const TArray<FTransform> Rest = AtRest(*Mesh);

		const FCataclysmBodyClips& Its = Body->Clips;
		for (const TCHAR* const Path : {Its.Rises, Its.Waits, Its.Walks, Its.Strikes, Its.FallsApart})
		{
			UAnimSequence* const Clip = Path ? LoadObject<UAnimSequence>(nullptr, Path) : nullptr;
			if (!Clip)
			{
				continue;
			}
			// THE EDITOR PACKS A CLIP WHEN IT IS FIRST NEEDED, and hands out the unpacked one until that is done.
			Clip->CacheDerivedDataForCurrentPlatform();
			TestTrue(FString::Printf(TEXT("set-up: %s is packed"), *Clip->GetName()), Clip->IsCompressedDataValid());
			// THE LIVING, AND THE REMAINS OF A DEAD ONE (`ACataclysmBodyRemains`), which play the last clip or wait.
			for (const bool bRemains : {false, true})
			{
				if (bRemains ? Path != Its.FallsApart && Path != Its.Waits : Path == Its.FallsApart)
				{
					continue;
				}
				USkeletalMeshComponent* const Shown = NewObject<USkeletalMeshComponent>(Owner);
				Shown->SetSkeletalMeshAsset(const_cast<USkeletalMesh*>(Mesh));
				Shown->RegisterComponentWithWorld(World);
				Anim::UseOn(Shown);
				Anim::LetTheHandKeepItsWeapon(Shown);
				if (bRemains)
				{
					Anim::LetBonesLeaveTheirPlaces(Shown);
				}
				Anim::PlayLoop(Shown, Clip, /*bLooping=*/false, /*PlayRate=*/1.0f);
				double Seconds = 0.0;
				FOff Shows;
				FOff Lost;
				FOff Between;
				const FFrameRate Pictures = Clip->GetDataModel()->GetFrameRate();
				for (const double Share : {0.0, 0.2, 0.4, 0.6, 0.8, 0.95})
				{
					const double Then = Share * Clip->GetPlayLength();
					Shown->TickAnimation(static_cast<float>(Then - Seconds), /*bNeedsValidRootMotion=*/false);
					Shown->RefreshBoneTransforms(nullptr);
					Seconds = Then;
					TArray<FTransform> Packed = InTheClip(*Mesh, *Clip, Seconds, /*bAsMade=*/false);
					const TArray<FTransform> Made = InTheClip(*Mesh, *Clip, Seconds, /*bAsMade=*/true);
					const double AtAPicture = Pictures.AsSeconds(FFrameTime(Pictures.AsFrameTime(Seconds).RoundToFrame()));
					const TArray<FTransform> PackedThen = InTheClip(*Mesh, *Clip, AtAPicture, /*bAsMade=*/false);
					const TArray<FTransform> MadeThen = InTheClip(*Mesh, *Clip, AtAPicture, /*bAsMade=*/true);
					for (const FBoneIndexType Bone : Shown->RequiredBones)
					{
						Lost.Look(PackedThen[Bone], MadeThen[Bone], Bones.GetBoneName(Bone), AtAPicture);
						Between.Look(Packed[Bone], Made[Bone], Bones.GetBoneName(Bone), Seconds);
					}
					if (bHasAWeaponsBone)
					{
						// THE WEAPON IS PUT INTO THE HAND: moved there as the clip moves it from its place at rest.
						Packed[Weapon] = Packed[Weapon].GetRelativeTransform(Rest[Weapon]) * Rest[Weapon].GetRelativeTransform(Rest[Hand]) * Packed[Hand];
					}
					for (const FBoneIndexType Bone : Shown->RequiredBones)
					{
						if (bHasAWeaponsBone && Bones.GetParentIndex(Bone) == Weapon)
						{
							// WHAT HANGS FROM THE WEAPON goes with it and carries nothing of the body.
							continue;
						}
						Shows.Look(Shown->GetComponentSpaceTransforms()[Bone], Packed[Bone], Bones.GetBoneName(Bone), Seconds);
						++Looked;
					}
				}
				const TCHAR* const Whose = bRemains ? TEXT("the remains") : TEXT("the living");
				TestTrue(FString::Printf(TEXT("**%s, %s: seen as the packed clip has it**: %s"), *Clip->GetName(), Whose, *Shows.Said()),
						 Shows.Cm < MostCm && Shows.Degrees < MostDegrees);
				AddInfo(FString::Printf(TEXT("%s, %s, %.0f pictures a second: shown %s; packed %s; between two pictures %s"), *Clip->GetName(), Whose,
										Pictures.AsDecimal(), *Shows.Said(), *Lost.Said(), *Between.Said()));
				Shown->DestroyComponent();
			}
		}
	}
	AddInfo(FString::Printf(TEXT("%d bodies, %d places of bones compared"), Seen.Num(), Looked));
	TestTrue(TEXT("set-up: Death's four servants at least"), WithAWeaponsBone >= 4 && Looked > 10000);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmLookEndsItselfTest,
	"Cataclysm.ServantsInAPackage.WhatEndsALookIsThereUntilItHasDoneSo",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * A Death look clears its own timers as it ends, and with a timer the function it calls. One that ends the look from inside such a function has
 * to be held by somebody else until it has returned: the packaged game overwrites what is freed, and stopped a second into a fight (2026-12-24).
 */
bool FCataclysmLookEndsItselfTest::RunTest(const FString&)
{
	UWorld* const World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(/*bInformEngineOfWorld=*/false); };
	AActor* const User = World->SpawnActor<AActor>();
	AActor* const Struck = World->SpawnActor<AActor>();
	for (const bool bByWhatKeepsIt : {true, false})
	{
		const FString Who = bByWhatKeepsIt ? TEXT("the function that asks what keeps it") : TEXT("a function it calls again and again");
		ACataclysmDeathShown* const Look = ACataclysmDeathShown::Begin(*World, /*On=*/nullptr, FVector::ZeroVector);
		if (!TestNotNull(TEXT("set-up: a look"), Look))
		{
			return false;
		}
		int32 Ran = 0;
		bool bStillThere = false;
		// `Held` IS HELD BY THE FUNCTION ALONE, so it goes with the last copy of that. What is read after the end is a local.
		const auto EndsIt = [Look, &Ran, &bStillThere](const TSharedRef<int32>& Held)
		{
			const TWeakPtr<int32> Watch = Held;
			bool& Answer = bStillThere;
			++Ran;
			Look->End();
			Answer = Watch.IsValid();
		};
		if (bByWhatKeepsIt)
		{
			// IT CARRIES NOTHING THAT WOULD KEEP IT, so the first question ends it.
			const TArray<FGameplayTag> KeptBy = {UCataclysmSkillEffects::StunnedTag()};
			CataclysmSkillVisualsFile::EndWithWhatKeepsIt(*Look, *World, *User, *Struck, NAME_None, KeptBy, /*AtMostSeconds=*/0.0f,
														  [EndsIt, Held = MakeShared<int32>(0)]() { EndsIt(Held); });
		}
		else
		{
			Look->Every(0.1f, [EndsIt, Held = MakeShared<int32>(0)](ACataclysmDeathShown&) { EndsIt(Held); });
		}
		CataclysmTestWorld::RunClock(World, 0.7f);
		TestEqual(FString::Printf(TEXT("%s ended it, once"), *Who), Ran, 1);
		TestTrue(FString::Printf(TEXT("**%s is still there when the look has ended**"), *Who), bStillThere);
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
