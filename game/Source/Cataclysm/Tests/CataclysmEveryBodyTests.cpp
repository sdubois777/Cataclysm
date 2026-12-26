// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/SkeletalMesh.h"
#include "HAL/FileManager.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Tests/CataclysmTestSkip.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryBodyMovesTest,
	"Cataclysm.EveryBody.InModelsHasASkeletonAndMovesInOneOfItsOwnClips",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/**
 * READ FROM DISK, because on 2026-12-24 an import saved two bodies before their skeleton had its final name: right in the editor that
 * had just made them, and without a skeleton in every game that loaded them. Such a body stands still and no movement of it is refused.
 */
bool FCataclysmEveryBodyMovesTest::RunTest(const FString&)
{
	TArray<FString> Files;
	// OUR OWN CREATURES' FOLDER TOO, where the Voidling's, the Watcher's and the Angler's bodies lie.
	for (const TCHAR* const Folder : {TEXT("Models"), TEXT("Creatures")})
	{
		IFileManager::Get().FindFilesRecursive(Files, *(FPaths::ProjectContentDir() / Folder), TEXT("*.uasset"), /*Files=*/true,
											   /*Directories=*/false, /*bClearFileNames=*/false);
	}
	TArray<const USkeletalMesh*> Bodies;
	TArray<const UAnimSequence*> Clips;
	for (const FString& File : Files)
	{
		// BY NAME FIRST: a texture need not be loaded to know that it is no body. A body is SK_ and a clip lies in a folder Clips.
		const FString Name = FPaths::GetBaseFilename(File);
		const bool bClip = File.Contains(TEXT("/Clips/"));
		// A WHIP HAS BONES AND IS NO BODY: its rope is reckoned and plays no clip (2026-12-25).
		if (File.Contains(TEXT("/Models/Weapons/")))
		{
			continue;
		}
		FString Package;
		if ((!bClip && !Name.StartsWith(TEXT("SK_"))) || !FPackageName::TryConvertFilenameToLongPackageName(File, Package))
		{
			continue;
		}
		UObject* const Loaded = StaticLoadObject(UObject::StaticClass(), nullptr, *(Package + TEXT(".") + Name));
		if (const USkeletalMesh* const Body = Cast<USkeletalMesh>(Loaded))
		{
			Bodies.Add(Body);
		}
		else if (const UAnimSequence* const Clip = Cast<UAnimSequence>(Loaded))
		{
			Clips.Add(Clip);
		}
	}
	if (Bodies.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("no body with bones is in game/Content/Models: nothing was checked"));
		return true;
	}

	// ONE BONE THAT THE BODY HAS, a centimetre or three degrees from where the clip begins.
	const auto Moves = [](const USkeletalMesh& Body, const UAnimSequence& Clip)
	{
		const FReferenceSkeleton& Bones = Clip.GetSkeleton()->GetReferenceSkeleton();
		for (int32 Bone = 0; Bone < Bones.GetRawBoneNum(); ++Bone)
		{
			if (Body.GetRefSkeleton().FindBoneIndex(Bones.GetBoneName(Bone)) == INDEX_NONE)
			{
				continue;
			}
			FTransform First;
			Clip.GetBoneTransform(First, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(0.0), /*bUseRawData=*/true);
			for (const double Part : {0.25, 0.5, 0.75})
			{
				FTransform Then;
				Clip.GetBoneTransform(Then, FSkeletonPoseBoneIndex(Bone), FAnimExtractContext(Part * Clip.GetPlayLength()),
									  /*bUseRawData=*/true);
				if (FVector::Dist(First.GetLocation(), Then.GetLocation()) > 1.0
					|| FMath::RadiansToDegrees(First.GetRotation().AngularDistance(Then.GetRotation())) > 3.0)
				{
					return true;
				}
			}
		}
		return false;
	};
	for (const USkeletalMesh* const Body : Bodies)
	{
		const USkeleton* const Skeleton = Body->GetSkeleton();
		if (!TestNotNull(*(Body->GetPathName() + TEXT(": it has a skeleton")), Skeleton))
		{
			continue;
		}
		const UAnimSequence* const Own = [&]() -> const UAnimSequence*
		{
			for (const UAnimSequence* const Clip : Clips)
			{
				if (Clip->GetSkeleton() == Skeleton && Moves(*Body, *Clip))
				{
					return Clip;
				}
			}
			return nullptr;
		}();
		TestNotNull(*(Body->GetPathName() + TEXT(": it moves in a clip made for its skeleton")), Own);
	}
	AddInfo(FString::Printf(TEXT("%d bodies and %d clips were read"), Bodies.Num(), Clips.Num()));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
