// Copyright Stephen Dubois. All Rights Reserved.

#include "CoreMinimal.h"
#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "AbilitySystem/CataclysmReadyAssets.h"
#include "Engine/StaticMesh.h"
#include "Misc/CoreDelegates.h"
#include "UObject/UObjectGlobals.h"

/**
 * A USE NEVER WAITS FOR ITS PICTURE (`FCataclysmReadyAssets`). Ruled 2026-12-22. Two engine meshes that nothing of the
 * game uses stand in for a skill's files, because those may be in memory already when this runs.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmReadyAssetsNeverWaits,
	"Cataclysm.ReadyAssets.AUseGoesOnWithoutWhatIsNotLoadedAndTheNextOneHasIt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmReadyAssetsNeverWaits::RunTest(const FString& Parameters)
{
	const TCHAR* const Late = TEXT("/Engine/EngineMeshes/s_cube_1cm_flippednormals.s_cube_1cm_flippednormals");
	const TCHAR* const Early = TEXT("/Engine/EngineMeshes/s_cube_1cm.s_cube_1cm");
	if (!TestNull(TEXT("set-up: the first mesh is not in memory"), FindObject<UStaticMesh>(nullptr, Late))
		|| !TestNull(TEXT("set-up: nor is the second"), FindObject<UStaticMesh>(nullptr, Early)))
	{
		return false;
	}
	const FCataclysmReadyAssets::FScopedDrawnGame Drawn;

	int32 Waited = 0;
	const FDelegateHandle Counting =
		FCoreDelegates::OnSyncLoadPackage.AddLambda([&Waited](const FString&) { ++Waited; });
	TestNull(TEXT("the first use goes on without it"), FCataclysmReadyAssets::Get<UStaticMesh>(Late));
	TestNull(TEXT("so does a second one while it is on its way"), FCataclysmReadyAssets::Get<UStaticMesh>(Late));
	TestEqual(TEXT("and the game waited for no file"), Waited, 0);
	FCoreDelegates::OnSyncLoadPackage.Remove(Counting);

	FlushAsyncLoading();
	TestNotNull(TEXT("a later use has it"), FCataclysmReadyAssets::Get<UStaticMesh>(Late));

	FCataclysmReadyAssets::LoadAhead({FString(Early)}, /*bWait=*/true);
	TestNotNull(TEXT("what was asked for early is there at the first use"), FCataclysmReadyAssets::Get<UStaticMesh>(Early));
	TestNull(TEXT("and a file that does not exist is never there"),
			 FCataclysmReadyAssets::Get<UStaticMesh>(TEXT("/Game/Effects/NoSuchFile.NoSuchFile")));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
