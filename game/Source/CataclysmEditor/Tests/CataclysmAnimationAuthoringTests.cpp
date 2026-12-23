// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Animation/AnimBlueprint.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "CataclysmAnimationAuthoring.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmPlayerGraphLegsTest,
	"Cataclysm.AnimationAuthoring.ThePlayersLegsWalkOnUnderAClip",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** Reads the graph the player plays. What it looks like has to be seen in the game. */
bool FCataclysmPlayerGraphLegsTest::RunTest(const FString&)
{
	const FString Path = FString(ACataclysmPlayerCharacter::AnimationBlueprintPath).LeftChop(2);
	UAnimBlueprint* Blueprint = LoadObject<UAnimBlueprint>(nullptr, *Path);
	if (!TestNotNull(TEXT("the player's animation Blueprint loads"), Blueprint))
	{
		return false;
	}
	TArray<UAnimGraphNode_LayeredBoneBlend*> Layers;
	TArray<UAnimGraphNode_TwoWayBlend*> Legs;
	for (UEdGraph* Graph : Blueprint->FunctionGraphs)
	{
		if (Graph && Graph->GetFName() == UEdGraphSchema_K2::GN_AnimGraph)
		{
			Graph->GetNodesOfClass(Layers);
			Graph->GetNodesOfClass(Legs);
		}
	}
	if (!TestEqual(TEXT("one blend lays the upper body over the legs"), Layers.Num(), 1)
		|| !TestEqual(TEXT("one blend chooses the legs"), Legs.Num(), 1))
	{
		return false;
	}
	const FAnimNode_LayeredBoneBlend& Layer = Layers[0]->Node;
	TestTrue(TEXT("THE CLIP MOVES WHAT IS ABOVE THE HIPS"),
			 Layer.LayerSetup.Num() == 1 && Layer.LayerSetup[0].BranchFilters.Num() == 1
				 && Layer.LayerSetup[0].BranchFilters[0].BoneName == UCataclysmAnimationAuthoring::UpperBodyBone);
	TestTrue(TEXT("and points where the clip points, whatever the hips do"), Layer.bMeshSpaceRotationBlend);

	const UEdGraphPin* const Chooses = Legs[0]->FindPin(TEXT("bAlphaBoolEnabled"));
	TestTrue(TEXT("THE LEGS ARE THE WALK'S WHILE THE PLAYER WALKS: the choice is joined to ShouldMove"),
			 Chooses && Chooses->LinkedTo.Num() == 1 && Chooses->LinkedTo[0]->GetName() == TEXT("ShouldMove"));
	TestTrue(TEXT("a Blueprint that already has this is refused, not changed twice"),
			 !UCataclysmAnimationAuthoring::LetTheLegsWalkUnderTheSlot(Blueprint).IsEmpty());
	return true;
}

#endif // WITH_AUTOMATION_TESTS
