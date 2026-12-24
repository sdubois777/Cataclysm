// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Character/CataclysmArtLookup.h"
#include "Character/CataclysmBruteCharacter.h"
#include "Character/CataclysmImpBodies.h"
#include "Character/CataclysmImpCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Misc/Guid.h"
#include "Misc/OutputDeviceRedirector.h"
#include "Misc/ScopeExit.h"
#include "Tests/CataclysmTestSkip.h"
#include "Tests/CataclysmTestWorld.h"
#include "UObject/Package.h"

/**
 * What a creature does on a machine that does not have its art pack: it looks for its body once in the process, says once
 * that the body is missing, and asks nothing of a mesh with no model.
 *
 * WHY IT IS TESTED. No pack is in git, so every worktree and every continuous integration run is such a machine, and the
 * test suite creates hundreds of thousands of creatures there. One whole run on 2026-12-21 wrote 1,029,332 warnings, 98 of
 * every 100 of them these, and the engine's test controller keeps every warning until the run ends.
 *
 * WHERE THE PACK IS INSTALLED a creature wears its body, so the tests that create one check that instead and say so.
 */
namespace CataclysmMissingArtTest
{
	/** Keeps the lines written to the log while it is alive that hold `Wanted`. */
	struct FScopedLines : public FOutputDevice
	{
		explicit FScopedLines(const TCHAR* InWanted)
			: Wanted(InWanted)
		{
			if (GLog)
			{
				GLog->AddOutputDevice(this);
			}
		}

		virtual ~FScopedLines()
		{
			if (GLog)
			{
				GLog->RemoveOutputDevice(this);
			}
		}

		virtual void Serialize(const TCHAR* Text, ELogVerbosity::Type Verbosity, const class FName& Category) override
		{
			if (Text && FCString::Strstr(Text, Wanted))
			{
				Lines.Add(FString(Text));
			}
		}

		/** Every line kept so far. Flushes first: the log buffers lines written from another thread. */
		TArray<FString> Kept()
		{
			if (GLog)
			{
				GLog->Flush();
			}
			return Lines;
		}

		const TCHAR* Wanted = nullptr;
		TArray<FString> Lines;
	};

	/** The engine's warning when a mesh with no model is asked for a bone or a socket. */
	const TCHAR* NoModelWarning = TEXT("No SkeletalMesh for Component");

	/** Five Imps spawned into a running world, as a floor spawns them. */
	TArray<ACataclysmImpCharacter*> SpawnFiveImps(UWorld* World)
	{
		TArray<ACataclysmImpCharacter*> Imps;
		for (int32 Index = 0; Index < 5; ++Index)
		{
			if (ACataclysmImpCharacter* Imp = World->SpawnActor<ACataclysmImpCharacter>(
					FVector(Index * 500.0f, 0.0f, 0.0f), FRotator::ZeroRotator))
			{
				Imps.Add(Imp);
			}
		}
		return Imps;
	}

	/** Whether the Imp's bodies are installed: true when the first wears one, and then every one of them must wear its own. */
	bool WearTheirBody(FAutomationTestBase& Test, const TArray<ACataclysmImpCharacter*>& Imps)
	{
		if (Imps[0]->GetMesh()->GetSkeletalMeshAsset() == nullptr)
		{
			return false;
		}
		for (const ACataclysmImpCharacter* Imp : Imps)
		{
			const USkeletalMesh* Body = Imp->GetMesh()->GetSkeletalMeshAsset();
			Test.TestEqual(TEXT("an Imp whose bodies are installed wears its own"), Body ? Body->GetPathName() : FString(),
						   FCataclysmImpBodies::MeshPath(Imp->GetBody()));
		}
		CataclysmTestSkip::ReportSkippedHalf(Test, TEXT("The Imp's bodies are installed, so no Imp here misses "
														"its body. That each wears it is checked; what one without it "
														"does is not."));
		return true;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMissingArtSearchedOnceTest,
	"Cataclysm.MissingArt.AFileThatIsNotThereIsSearchedForOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMissingArtSearchedOnceTest::RunTest(const FString&)
{
	// A PATH OF THIS RUN'S OWN, because what is remembered lasts as long as the process does.
	const FString Name = FGuid::NewGuid().ToString();
	const FString Missing = FString::Printf(TEXT("/Game/NoSuchPack/%s.%s"), *Name, *Name);

	const int32 Before = CataclysmArtLookup::Searches();
	for (int32 Time = 0; Time < 5; ++Time)
	{
		TestNull(TEXT("an asset whose file is not there is not found"), CataclysmArtLookup::TryLoad(*Missing));
	}
	TestEqual(TEXT("and five calls search for it once"), CataclysmArtLookup::Searches() - Before, 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMissingArtSaidOnceTest,
	"Cataclysm.MissingArt.AMissingFileIsNewsTheFirstTimeOnly",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMissingArtSaidOnceTest::RunTest(const FString&)
{
	const FString First = TEXT("/Game/NoSuchPack/") + FGuid::NewGuid().ToString();
	const FString Second = TEXT("/Game/NoSuchPack/") + FGuid::NewGuid().ToString();
	TestTrue(TEXT("the first creature to miss a file says so"), CataclysmArtLookup::FirstTimeMissing(*First));
	TestFalse(TEXT("the next one does not"), CataclysmArtLookup::FirstTimeMissing(*First));
	TestTrue(TEXT("another file is news of its own"), CataclysmArtLookup::FirstTimeMissing(*Second));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMissingArtPresentFileTest,
	"Cataclysm.MissingArt.AFileThatIsThereIsLoadedOnEveryCall",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMissingArtPresentFileTest::RunTest(const FString&)
{
	// THE CASE OF A MACHINE WITH THE PACKS, asked of an asset every machine has.
	int32 Before = CataclysmArtLookup::Searches();
	for (int32 Time = 0; Time < 3; ++Time)
	{
		const UObject* Found = CataclysmArtLookup::TryLoad(TEXT("/Engine/BasicShapes/Cube.Cube"));
		TestEqual(TEXT("an asset whose file is there is found"), Found ? Found->GetPathName() : FString(),
				  FString(TEXT("/Engine/BasicShapes/Cube.Cube")));
	}
	TestEqual(TEXT("and each call asks the engine for it"), CataclysmArtLookup::Searches() - Before, 3);

	// A LOAD THAT FAILS ALTHOUGH ITS FILE IS THERE IS NOT REMEMBERED: the next call tries again, as every call did.
	Before = CataclysmArtLookup::Searches();
	for (int32 Time = 0; Time < 2; ++Time)
	{
		TestNull(TEXT("an object its file does not hold is not found"),
				 CataclysmArtLookup::TryLoad(TEXT("/Engine/EngineDebugMaterials/HeatmapGradient.NoSuchObject")));
	}
	TestEqual(TEXT("and each call asks the engine for it again"), CataclysmArtLookup::Searches() - Before, 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMissingArtImpsSearchTest,
	"Cataclysm.MissingArt.ImpsWithoutTheirBodiesSearchForEachOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMissingArtImpsSearchTest::RunTest(const FString&)
{
	using namespace CataclysmMissingArtTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	// TEN FIRST, so that each of the ten bodies has been searched for: every Imp wears the next.
	SpawnFiveImps(World);
	SpawnFiveImps(World);
	const int32 Before = CataclysmArtLookup::Searches();
	const TArray<ACataclysmImpCharacter*> Imps = SpawnFiveImps(World);
	const int32 Searches = CataclysmArtLookup::Searches() - Before;
	if (!TestEqual(TEXT("set-up: five Imps"), Imps.Num(), 5) || WearTheirBody(*this, Imps))
	{
		return true;
	}

	TestEqual(TEXT("five more Imps do not search again for bodies that are not there"), Searches, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMissingArtImpsSayTest,
	"Cataclysm.MissingArt.FiveImpsWithoutTheirBodiesSaySoAtMostOnce",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMissingArtImpsSayTest::RunTest(const FString&)
{
	using namespace CataclysmMissingArtTest;

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FScopedLines Said(TEXT("Imp body not found at"));
	const TArray<ACataclysmImpCharacter*> Imps = SpawnFiveImps(World);
	const int32 Times = Said.Kept().Num();
	if (!TestEqual(TEXT("set-up: five Imps"), Imps.Num(), 5) || WearTheirBody(*this, Imps))
	{
		return true;
	}

	TestTrue(FString::Printf(TEXT("five Imps say at most once that their body is missing: %d"), Times), Times <= 1);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmMissingArtBruteRockTest,
	"Cataclysm.MissingArt.ABrutesRockRegistersOnlyOnAMeshWithAModel",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmMissingArtBruteRockTest::RunTest(const FString&)
{
	using namespace CataclysmMissingArtTest;

	// CONTROL: the count sees the engine's warning. Without this a count that sees nothing would read as no warnings.
	{
		FScopedLines Asked(NoModelWarning);
		NewObject<USkeletalMeshComponent>(GetTransientPackage())->GetSocketTransform(TEXT("hand_r"));
		if (!TestTrue(TEXT("CONTROL: a mesh with no model warns when it is asked for a bone"), Asked.Kept().Num() > 0))
		{
			return false;
		}
	}

	UWorld* World = CataclysmTestWorld::MakeWorldThatHasBegunPlay();
	if (!TestNotNull(TEXT("world"), World))
	{
		return false;
	}
	ON_SCOPE_EXIT { World->DestroyWorld(false); };

	FScopedLines Asked(NoModelWarning);
	ACataclysmBruteCharacter* Brute =
		World->SpawnActor<ACataclysmBruteCharacter>(FVector::ZeroVector, FRotator::ZeroRotator);
	if (!TestNotNull(TEXT("brute"), Brute) || !TestNotNull(TEXT("its rock"), Brute->CarriedRock.Get()))
	{
		return false;
	}
	Brute->SetActorLocation(FVector(300.0f, 0.0f, 0.0f));
	TestEqual(TEXT("nothing asks an empty mesh for the hand while a Brute is created and moved"), Asked.Kept().Num(),
			  0);

	if (Brute->GetMesh()->GetSkeletalMeshAsset())
	{
		TestTrue(TEXT("a Brute with its model registers its rock"), Brute->CarriedRock->IsRegistered());
		CataclysmTestSkip::ReportSkippedHalf(*this, TEXT("The Paragon Rampage pack is installed, so this Brute has its "
														 "model. That its rock registers is checked; what a Brute "
														 "without the model does is not."));
	}
	else
	{
		TestFalse(TEXT("a Brute with no model leaves its rock unregistered"), Brute->CarriedRock->IsRegistered());
	}

	// AND WITH A MODEL THE ROCK IS LEFT TO REGISTER, on every machine: the engine's cube stands in for the pack's model.
	USkeletalMesh* StandIn = LoadObject<USkeletalMesh>(nullptr, TEXT("/Engine/EngineMeshes/SkeletalCube.SkeletalCube"));
	if (!TestNotNull(TEXT("set-up: the engine's skeletal cube"), StandIn))
	{
		return false;
	}
	Brute->GetMesh()->SetSkeletalMesh(StandIn);
	Brute->CarriedRock->bAutoRegister = true;
	Brute->PreRegisterAllComponents();
	TestTrue(TEXT("with a model on the mesh the rock is left to register"), Brute->CarriedRock->bAutoRegister);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
