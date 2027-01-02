// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Animation/AnimSequence.h"
#include "Cataclysm.h"
#include "Character/CataclysmAbominationMoves.h"
#include "Character/CataclysmArtLookup.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/SkeletalMeshSocket.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Tests/CataclysmTestSkip.h"

/**
 * THE BODY OF DEATH'S BOSS AS ITS FILES HOLD IT, which `tools/models/abomination_import.py` made: what the two fights reach
 * for by name is there. The movements' names and lengths are the fights' own test
 * (`Cataclysm.Abomination.EveryMovementIsInTheTableAndWhatIsNotMadeIsNamed`); this one is the body's side of the same
 * agreement (`deaths_boss_names.md`). Without the files it names every one that is missing and says it checked nothing.
 */
namespace CataclysmAbominationBodyTest
{
	using FMoves = FCataclysmAbominationMoves;

	struct FNamedSocket
	{
		const TCHAR* Name;
		const TCHAR* Bone;
	};

	/** Where the light of the chest and of the eyes sits, where the thrown corpse is torn out, and where a fallen city's bell hangs. */
	const FNamedSocket Sockets[] = {
		{TEXT("chest_light"), TEXT("spine_02")}, {TEXT("eye_l"), TEXT("head")}, {TEXT("eye_r"), TEXT("head")},
		{TEXT("torn_out"), TEXT("upperarm_r")}, {TEXT("bell_0"), TEXT("lowerarm_l")}, {TEXT("bell_1"), TEXT("lowerarm_r")},
		{TEXT("bell_2"), TEXT("upperarm_l")}, {TEXT("bell_3"), TEXT("upperarm_r")}, {TEXT("bell_4"), TEXT("spine_01")},
		{TEXT("bell_5"), TEXT("spine_01")}, {TEXT("bell_6"), TEXT("thigh_l")}, {TEXT("bell_7"), TEXT("thigh_r")},
		{TEXT("bell_8"), TEXT("spine_03")}, {TEXT("bell_9"), TEXT("spine_03")}};

	/** The chest's clips are laid on `spine_01`; `c_arm_r_6` is the corpse that is thrown, which the clip makes small. */
	const TCHAR* const Bones[] = {TEXT("pelvis"), TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03"), TEXT("head"), TEXT("jaw"),
								  TEXT("hand_l"), TEXT("hand_r"), TEXT("foot_l"), TEXT("foot_r"), TEXT("c_arm_r_6")};

	constexpr int32 Levels = 3;
	constexpr int32 Places = 3;
	/** The order's limit for the body near, and what the farthest level may still cost. */
	constexpr int32 MostTrianglesNear = 60000;
	constexpr int32 MostTrianglesFar = 10000;
	/** The order's limit for its bones, the root among them: each one is worked out in every frame it is seen. */
	constexpr int32 MostBones = 150;
	const TCHAR* const Folder = TEXT("/Game/Creatures/Abomination/");
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationBodyTest, "Cataclysm.AbominationBody.ItsFilesHoldWhatTheFightsReachFor",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationBodyTest::RunTest(const FString&)
{
	using namespace CataclysmAbominationBodyTest;

	// THE LIST NEEDS NO FILE: as many sockets as the names' page has, each named once.
	TSet<FString> Named;
	for (const FNamedSocket& One : Sockets)
	{
		Named.Add(One.Name);
	}
	TestEqual(TEXT("**fourteen sockets, each named once**"), Named.Num(), 14);
	TestEqual(TEXT("a socket for each bell that can hang"), Named.Num() - 4, FMoves::MostBells);

	TArray<FString> Missing;
	for (const FString& File : FMoves::Files())
	{
		if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(File)))
		{
			Missing.Add(FPackageName::ObjectPathToObjectName(File));
		}
	}
	if (!Missing.IsEmpty())
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, FString::Printf(TEXT("%d of the %d files of the Cursed Abomination's body are not here: %s"),
																   Missing.Num(), FMoves::Files().Num(), *FString::Join(Missing, TEXT(", "))));
	}
	const USkeletalMesh* const Body = Missing.Contains(TEXT("SK_Abomination")) ? nullptr : Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(FMoves::BodyPath));
	if (!Body)
	{
		TestTrue(TEXT("**the body loads when its file is here**"), Missing.Contains(TEXT("SK_Abomination")));
		return true;
	}

	// ITS LEVELS: three of its own, each with fewer triangles than the one before.
	const FSkeletalMeshRenderData* const Drawn = Body->GetResourceForRendering();
	if (TestNotNull(TEXT("the body can be drawn"), Drawn) && TestEqual(TEXT("**it has three levels**"), Drawn->LODRenderData.Num(), Levels))
	{
		const int32 Near = static_cast<int32>(Drawn->LODRenderData[0].GetTotalFaces());
		const int32 Middle = static_cast<int32>(Drawn->LODRenderData[1].GetTotalFaces());
		const int32 Far = static_cast<int32>(Drawn->LODRenderData[2].GetTotalFaces());
		// THE FIGHT'S CAMERA SHOWS THE FIRST (`SCREEN_SIZES` in tools/models/abomination_import.py); the second begins farther off than any fight.
		AddInfo(FString::Printf(TEXT("triangles of the first level, which the fight's camera shows, of the second and of the third: %d, %d, %d"), Near, Middle, Far));
		TestTrue(FString::Printf(TEXT("**near it has at most %d triangles: %d**"), MostTrianglesNear, Near), Near <= MostTrianglesNear);
		TestTrue(FString::Printf(TEXT("**each level has fewer than the one before: %d, %d, %d**"), Near, Middle, Far), Middle < Near && Far < Middle);
		TestTrue(FString::Printf(TEXT("**far it has at most %d triangles: %d**"), MostTrianglesFar, Far), Far <= MostTrianglesFar);
	}

	// ITS BONES AND SOCKETS, by the names the fights use.
	const FReferenceSkeleton& Skeleton = Body->GetRefSkeleton();
	for (const TCHAR* const Bone : Bones)
	{
		TestTrue(FString::Printf(TEXT("**it has the bone %s**"), Bone), Skeleton.FindBoneIndex(FName(Bone)) != INDEX_NONE);
	}
	for (const FNamedSocket& One : Sockets)
	{
		const USkeletalMeshSocket* const Socket = Body->FindSocket(FName(One.Name));
		if (TestNotNull(FString::Printf(TEXT("**it has the socket %s**"), One.Name), Socket))
		{
			TestEqual(FString::Printf(TEXT("**%s is on its bone**"), One.Name), Socket->BoneName, FName(One.Bone));
		}
	}

	// EVERY PLACE WEARS A MATERIAL OF ITS OWN with the two numbers the fights set.
	TestEqual(TEXT("**it has so many places**"), Body->GetMaterials().Num(), Places);
	for (const FSkeletalMaterial& Place : Body->GetMaterials())
	{
		const UMaterialInterface* const Wears = Place.MaterialInterface;
		const FString Path = GetPathNameSafe(Wears);
		TestTrue(FString::Printf(TEXT("**its place %s wears a material of its own: %s**"), *Place.MaterialSlotName.ToString(), *Path), Path.StartsWith(Folder));
		for (const TCHAR* const Number : {TEXT("Glow"), TEXT("FacesLit")})
		{
			float Value = -1.0f;
			TestTrue(FString::Printf(TEXT("**the material of %s has the number %s**"), *Place.MaterialSlotName.ToString(), Number),
					 Wears && Wears->GetScalarParameterValue(FName(Number), Value));
		}
	}

	// THE TWO THINGS WITHOUT BONES: the corpse it throws lies round its origin, and the bell hangs from its own.
	if (const UStaticMesh* const Thrown = Missing.Contains(TEXT("SM_Abomination_Thrown")) ? nullptr : Cast<UStaticMesh>(CataclysmArtLookup::TryLoad(FMoves::ThrownPath)))
	{
		const FBox Box = Thrown->GetBoundingBox();
		TestTrue(FString::Printf(TEXT("**the thrown corpse lies round its origin: its middle is %s**"), *Box.GetCenter().ToCompactString()), Box.GetCenter().Size() < 3.0);
		TestTrue(FString::Printf(TEXT("**it is as long as a corpse: %.0f cm**"), Box.GetSize().GetMax()), Box.GetSize().GetMax() > 120.0 && Box.GetSize().GetMax() < 220.0);
		TestTrue(TEXT("**the thrown corpse wears a material of its own**"), GetPathNameSafe(Thrown->GetMaterial(0)).StartsWith(Folder));
	}
	if (const UStaticMesh* const Bell = Missing.Contains(TEXT("SM_Abomination_Bell")) ? nullptr : Cast<UStaticMesh>(CataclysmArtLookup::TryLoad(FMoves::BellPath)))
	{
		const FBox Box = Bell->GetBoundingBox();
		TestTrue(FString::Printf(TEXT("**the bell hangs from its origin: it reaches from %.0f to %.0f cm**"), Box.Min.Z, Box.Max.Z), Box.Max.Z < 6.0 && Box.Min.Z < -40.0);
		TestTrue(TEXT("**the bell wears a material of its own**"), GetPathNameSafe(Bell->GetMaterial(0)).StartsWith(Folder));
	}
	return true;
}

/** Its bones stay within the order's limit. A body brought in with more (a bone for the armature, or leaf bones) fails here and not in the frame rate. */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmAbominationBonesTest, "Cataclysm.AbominationBody.ItHasNoMoreBonesThanTheOrderAllows",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmAbominationBonesTest::RunTest(const FString&)
{
	using namespace CataclysmAbominationBodyTest;
	if (!FPackageName::DoesPackageExist(FPackageName::ObjectPathToPackageName(FString(FMoves::BodyPath))))
	{
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("the Cursed Abomination's body is not here, so its bones are not counted"));
		return true;
	}
	const USkeletalMesh* const Body = Cast<USkeletalMesh>(CataclysmArtLookup::TryLoad(FMoves::BodyPath));
	if (!TestNotNull(TEXT("**the body loads when its file is here**"), Body))
	{
		return false;
	}
	const int32 Count = Body->GetRefSkeleton().GetNum();
	TestTrue(FString::Printf(TEXT("**it has at most %d bones: %d**"), MostBones, Count), Count > 0 && Count <= MostBones);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
