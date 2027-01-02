// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Character/CataclysmBodyBones.h"
#include "Character/CataclysmDressedCreatureCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/UObjectIterator.h"

namespace CataclysmBodyBonesTest
{
	using EPart = ECataclysmBodyPart;

	/** How many of the four feet a body stands on have a bone: hind feet, and the hands of what goes on four. */
	int32 FeetOf(const USkeletalMesh* Body)
	{
		int32 Feet = 0;
		for (const EPart Foot : {EPart::LeftFoot, EPart::RightFoot, EPart::LeftHand, EPart::RightHand})
		{
			Feet += FCataclysmBodyBones::Find(Body, Foot).IsNone() ? 0 : 1;
		}
		return Feet;
	}

	/** Every file that a creature names as a thing its attacks show, as the Splinterer its tear: it may have bones and is no body. */
	TSet<FString> ThingsOfAttacks()
	{
		TSet<FString> Things;
		for (TObjectIterator<UClass> It; It; ++It)
		{
			if (It->IsChildOf(ACataclysmDressedCreatureCharacter::StaticClass()) && It->IsNative())
			{
				for (const TCHAR* Thing : GetDefault<ACataclysmDressedCreatureCharacter>(*It)->ThingsItsBlowsShow())
				{
					Things.Add(Thing);
				}
			}
		}
		return Things;
	}
}

// EVERY BODY WITH BONES THAT WE MADE, whichever creature will wear it: a new one whose bones have names of their own fails here
// by its name, and its names belong into the lists of `CataclysmBodyBones.cpp`.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodyBonesOwnBodiesTest, "Cataclysm.BodyBones.EveryBodyOfOurOwnHasAChestHipsAndTwoFeet",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodyBonesOwnBodiesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBodyBonesTest;

	const TArray<FString> Folders = {TEXT("/Game/Models"), TEXT("/Game/Creatures")};
	IAssetRegistry& Registry = IAssetRegistry::GetChecked();
	Registry.ScanPathsSynchronous(Folders);
	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.ClassPaths.Add(USkeletalMesh::StaticClass()->GetClassPathName());
	for (const FString& Folder : Folders)
	{
		Filter.PackagePaths.Add(FName(Folder));
	}
	TArray<FAssetData> Files;
	Registry.GetAssets(Filter, Files);

	const TSet<FString> Things = ThingsOfAttacks();
	int32 Imps = 0;
	int32 Sentinels = 0;
	int32 Voidlings = 0;
	for (const FAssetData& File : Files)
	{
		const FString Name = File.AssetName.ToString();
		// A WHIP HAS BONES AND IS NO BODY (2026-12-25).
		if (File.PackagePath.ToString().StartsWith(TEXT("/Game/Models/Weapons")))
		{
			continue;
		}
		// NOR IS A COAT THAT HANGS ON A BODY: the Siege Commander's has a chest and hips and no feet (2027-01-02).
		if (Name.EndsWith(TEXT("_Coat")))
		{
			continue;
		}
		// NOR IS WHAT AN ATTACK SHOWS (2026-12-30). That no creature wears one of these the next test asks.
		if (Things.Contains(File.GetObjectPathString()))
		{
			continue;
		}
		const USkeletalMesh* Body = Cast<USkeletalMesh>(File.GetAsset());
		if (!TestNotNull(Name + TEXT(" loads"), Body))
		{
			continue;
		}
		TestFalse(Name + TEXT(" has a chest"), FCataclysmBodyBones::Find(Body, EPart::Chest).IsNone());
		TestFalse(Name + TEXT(" has hips"), FCataclysmBodyBones::Find(Body, EPart::Hips).IsNone());
		TestTrue(Name + TEXT(" has two feet"), FeetOf(Body) >= 2);
		const bool bImp = Name.StartsWith(TEXT("SK_Imp_"));
		const bool bSentinel = Name == TEXT("SK_Sentinel");
		Imps += bImp;
		Sentinels += bSentinel;
		Voidlings += Name.StartsWith(TEXT("SK_Voidling_"));
		for (int32 Part = 0; (bImp || bSentinel) && Part < static_cast<int32>(EPart::Count); ++Part)
		{
			TestFalse(FString::Printf(TEXT("%s has part %d"), *Name, Part),
					  FCataclysmBodyBones::Find(Body, static_cast<EPart>(Part)).IsNone());
		}
	}
	// CONTROL: the ones that are in git were looked at.
	TestEqual(TEXT("ten Imps"), Imps, 10);
	TestEqual(TEXT("the Sentinel"), Sentinels, 1);
	TestEqual(TEXT("eight Voidlings"), Voidlings, 8);

	// ONE PART, ONE BONE: no name stands in two lists.
	TMap<FName, int32> Seen;
	for (int32 Part = 0; Part < static_cast<int32>(EPart::Count); ++Part)
	{
		for (const FName& Name : FCataclysmBodyBones::NamesOf(static_cast<EPart>(Part)))
		{
			TestEqual(Name.ToString() + TEXT(" is in one list"), Seen.FindRef(Name, Part), Part);
			Seen.Add(Name, Part);
		}
	}
	TestEqual(TEXT("the right side's names are the left's"), FCataclysmBodyBones::NamesOf(EPart::RightFoot)[0], FName(TEXT("foot_r")));
	TestTrue(TEXT("nothing has no bone"), FCataclysmBodyBones::Find(static_cast<const USkeletalMesh*>(nullptr), EPart::Chest).IsNone());
	return true;
}

// AND WHAT EVERY KIND OF ENEMY WEARS IN THE GAME, the bought bodies too as far as they are here.
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmBodyBonesEnemiesTest, "Cataclysm.BodyBones.EveryEnemyThatWearsABodyHasAChestAndHips",
								 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmBodyBonesEnemiesTest::RunTest(const FString& Parameters)
{
	using namespace CataclysmBodyBonesTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("set-up: a world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };
	TArray<UClass*> Kinds;
	for (TObjectIterator<UClass> It; It; ++It)
	{
		if (It->IsChildOf(ACataclysmEnemyCharacter::StaticClass()) && It->IsNative()
			&& !It->HasAnyClassFlags(CLASS_Abstract | CLASS_NewerVersionExists))
		{
			Kinds.Add(*It);
		}
	}
	FActorSpawnParameters Always;
	Always.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	const TSet<FString> Things = ThingsOfAttacks();
	TestFalse(TEXT("CONTROL: creatures name things their attacks show"), Things.IsEmpty());
	int32 Worn = 0;
	TArray<FString> Bare;
	for (UClass* const Kind : Kinds)
	{
		ACataclysmEnemyCharacter* Made =
			World->SpawnActor<ACataclysmEnemyCharacter>(Kind, FVector::ZeroVector, FRotator::ZeroRotator, Always);
		if (!TestNotNull(Kind->GetName() + TEXT(" is made"), Made))
		{
			continue;
		}
		if (Made->GetMesh()->GetSkeletalMeshAsset())
		{
			++Worn;
			TestFalse(Kind->GetName() + TEXT(" wears a body and not a thing of an attack"),
					  Things.Contains(Made->GetMesh()->GetSkeletalMeshAsset()->GetPathName()));
			TestFalse(Kind->GetName() + TEXT(" has a chest"), FCataclysmBodyBones::Find(Made->GetMesh(), EPart::Chest).IsNone());
			TestFalse(Kind->GetName() + TEXT(" has hips"), FCataclysmBodyBones::Find(Made->GetMesh(), EPart::Hips).IsNone());
		}
		else
		{
			Bare.Add(Kind->GetName());
		}
		Made->Destroy();
	}
	TestTrue(TEXT("CONTROL: at least the Imp, the Sentinel and the Voidling wear one"), Worn >= 3);
	if (!Bare.IsEmpty())
	{
		Bare.Sort();
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("no body with bones on ") + FString::Join(Bare, TEXT(", "))
			+ TEXT(": it has none, or its pack is not in this checkout"));
	}
	return true;
}

#endif // WITH_AUTOMATION_TESTS
