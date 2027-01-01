// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmTownPieces.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "StaticMeshResources.h"

/**
 * The pieces of the Void's town as the game finds them. That the table tells what the pieces are is asked in Python, `tools/tests/test_void_pieces.py`,
 * where they are made; here it is asked that the engine has the same ones.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownPiecesModelsTest, "Cataclysm.TownPieces.EveryRowHasItsModelInItsOwnLook", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTownPiecesModelsTest::RunTest(const FString&)
{
	const TMap<ECataclysmTownPieceLook, FString> Looks = {{ECataclysmTownPieceLook::House, TEXT("MI_Void_House")}, {ECataclysmTownPieceLook::Chapel, TEXT("MI_Void_Chapel")}, {ECataclysmTownPieceLook::Arm, TEXT("MI_Void_Arm")},
		{ECataclysmTownPieceLook::ArmLying, TEXT("MI_Void_ArmLying")}, {ECataclysmTownPieceLook::ArmToCity, TEXT("MI_Void_ArmToCity")}, {ECataclysmTownPieceLook::Growth, TEXT("MI_Void_Growth")},
		{ECataclysmTownPieceLook::Things, TEXT("MI_Void_Things")}, {ECataclysmTownPieceLook::Sunken, TEXT("MI_Void_Sunken")}, {ECataclysmTownPieceLook::City, TEXT("MI_Void_City")}};
	TestTrue(TEXT("there are rows"), CataclysmTownPieces::All().Num() > 50);
	for (const FCataclysmTownPieceRow& Row : CataclysmTownPieces::All())
	{
		TestEqual(FString::Printf(TEXT("%s is found by its name"), Row.Name), CataclysmTownPieces::Find(Row.Name), &Row);
		UStaticMesh* const Model = CataclysmTownPieces::ModelOf(Row);
		if (!TestNotNull(FString::Printf(TEXT("**%s has its model**"), Row.Name), Model))
		{
			continue;
		}
		const UMaterialInterface* const Look = Model->GetMaterial(0);
		TestEqual(FString::Printf(TEXT("%s has one slot"), Row.Name), Model->GetStaticMaterials().Num(), 1);
		TestEqual(FString::Printf(TEXT("**%s wears its look**"), Row.Name), Look ? Look->GetName() : FString(), Looks[Row.Look]);
		// WHAT SWAYS has a box larger by 14 cm.
		const FBox Box = Model->GetBoundingBox();
		TestTrue(FString::Printf(TEXT("%s reaches from %s to %s, and its row says %s to %s"), Row.Name, *Box.Min.ToCompactString(), *Box.Max.ToCompactString(), *Row.Low.ToCompactString(), *Row.High.ToCompactString()),
				 Box.Min.Equals(Row.Low, 15.0) && Box.Max.Equals(Row.High, 15.0));
		if ((Row.Look == ECataclysmTownPieceLook::Arm || Row.Look == ECataclysmTownPieceLook::ArmLying || Row.Look == ECataclysmTownPieceLook::ArmToCity || Row.Look == ECataclysmTownPieceLook::Growth) && Model->GetRenderData() && Model->GetRenderData()->LODResources.Num() > 0)
		{
			const FStaticMeshLODResources& Resources = Model->GetRenderData()->LODResources[0];
			TestTrue(FString::Printf(TEXT("**%s kept the places its eyes are written in**"), Row.Name), Resources.VertexBuffers.StaticMeshVertexBuffer.GetNumTexCoords() >= 4);
			TestTrue(FString::Printf(TEXT("%s kept its colours"), Row.Name), Resources.bHasColorVertexData != 0);
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmTownPiecesPlayerTest, "Cataclysm.TownPieces.ThePlayersPlaceReachesTheEyes", EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FCataclysmTownPiecesPlayerTest::RunTest(const FString&)
{
	UWorld* const World = UWorld::CreateWorld(EWorldType::Game, /*bInformEngineOfWorld=*/false);
	TestTrue(TEXT("**the collection takes a place**"), CataclysmTownPieces::TellThePlayersPlace(World, FVector(100.0, 200.0, 300.0)));
	TestTrue(TEXT("**and that there is none**"), CataclysmTownPieces::TellThePlayersPlace(World, {}));
	TestFalse(TEXT("without a world nothing is told"), CataclysmTownPieces::TellThePlayersPlace(nullptr, FVector::ZeroVector));
	World->DestroyWorld(/*bInformEngineOfWorld=*/false);
	return true;
}

#endif // WITH_AUTOMATION_TESTS
