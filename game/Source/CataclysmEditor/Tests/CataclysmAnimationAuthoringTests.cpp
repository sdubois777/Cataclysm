// Copyright Stephen Dubois. All Rights Reserved.

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_Mirror.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "CataclysmAnimationAuthoring.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "EdGraph/EdGraph.h"
#include "EdGraphSchema_K2.h"
#include "Engine/SkeletalMesh.h"
#include "UObject/Package.h"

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
	TArray<UAnimGraphNode_Mirror*> Mirrors;
	TArray<UAnimGraphNode_Slot*> Slots;
	for (UEdGraph* Graph : Blueprint->FunctionGraphs)
	{
		if (Graph && Graph->GetFName() == UEdGraphSchema_K2::GN_AnimGraph)
		{
			Graph->GetNodesOfClass(Layers);
			Graph->GetNodesOfClass(Legs);
			Graph->GetNodesOfClass(Mirrors);
			Graph->GetNodesOfClass(Slots);
		}
	}
	if (!TestEqual(TEXT("one blend lays the upper body over the legs, and one turns the walking legs with the clip"), Layers.Num(), 2)
		|| !TestEqual(TEXT("one blend chooses the legs"), Legs.Num(), 1))
	{
		return false;
	}
	const bool bUpperFirst = Layers[0]->Node.LayerSetup.Num() == 1 && Layers[0]->Node.LayerSetup[0].BranchFilters.Num() == 1;
	const FAnimNode_LayeredBoneBlend& Layer = Layers[bUpperFirst ? 0 : 1]->Node;
	const FAnimNode_LayeredBoneBlend& Turns = Layers[bUpperFirst ? 1 : 0]->Node;
	// THE ROOT ALONE IS THE CLIP'S, so that a full turn turns the running legs too (the owner, 2026-12-25); all that hangs from it runs on.
	if (TestTrue(TEXT("THE WALK'S BLEND NAMES THE ROOT AND WHAT HANGS FROM IT"), Turns.LayerSetup.Num() == 1 && Turns.LayerSetup[0].BranchFilters.Num() == 4))
	{
		for (const FBranchFilter& One : Turns.LayerSetup[0].BranchFilters)
		{
			TestEqual(*FString::Printf(TEXT("only the root is taken from the clip: %s"), *One.BoneName.ToString()), One.BlendDepth, One.BoneName == TEXT("root") ? 0 : -1);
		}
	}
	TestTrue(TEXT("THE CLIP MOVES WHAT IS ABOVE THE HIPS"),
			 Layer.LayerSetup.Num() == 1 && Layer.LayerSetup[0].BranchFilters.Num() == 1
				 && Layer.LayerSetup[0].BranchFilters[0].BoneName == UCataclysmAnimationAuthoring::UpperBodyBone);
	TestTrue(TEXT("and points where the clip points, whatever the hips do"), Layer.bMeshSpaceRotationBlend);

	const UEdGraphPin* const Chooses = Legs[0]->FindPin(TEXT("bAlphaBoolEnabled"));
	TestTrue(TEXT("THE LEGS ARE THE WALK'S WHILE THE PLAYER WALKS: the choice is joined to ShouldMove"),
			 Chooses && Chooses->LinkedTo.Num() == 1 && Chooses->LinkedTo[0]->GetName() == TEXT("ShouldMove"));
	TestEqual(TEXT("THE LEFT HAND'S SLOT IS THE ONE THE PLAYER PLAYS INTO"), UCataclysmAnimationAuthoring::LeftHandSlot,
			  ACataclysmPlayerCharacter::LeftHandSlotName);
	TestEqual(TEXT("it lies between two mirrors, so that the walk is turned back"), Mirrors.Num(), 2);
	for (const UAnimGraphNode_Mirror* Mirror : Mirrors)
	{
		TestNotNull(TEXT("and each knows which bone is the other side of which"), Mirror->Node.GetMirrorDataTable());
	}
	TestTrue(TEXT("one slot for each hand"),
			 Slots.Num() == 2 && Slots.ContainsByPredicate([](const UAnimGraphNode_Slot* One)
			 { return One->Node.SlotName == UCataclysmAnimationAuthoring::LeftHandSlot; }));
	TestTrue(TEXT("a Blueprint that already has this is refused, not changed twice"),
			 !UCataclysmAnimationAuthoring::LetTheLegsWalkUnderTheSlot(Blueprint, nullptr).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCataclysmEveryPictureIsPackedTest,
	"Cataclysm.AnimationAuthoring.AClipAScriptWroteIsPackedAtTheRateItWasMadeAt",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

/** As `put_keys` in tools/generate_own_movements.py writes one: the rate, then the number of pictures. */
bool FCataclysmEveryPictureIsPackedTest::RunTest(const FString&)
{
	const USkeletalMesh* const Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple"));
	if (!TestNotNull(TEXT("set-up: the player's body"), Mesh))
	{
		return false;
	}
	UAnimSequence* const Clip = NewObject<UAnimSequence>(GetTransientPackage(), NAME_None, RF_Transient);
	Clip->SetSkeleton(const_cast<USkeleton*>(Mesh->GetSkeleton()));
	const FFrameRate Made(60, 1);
	IAnimationDataController& Writes = Clip->GetController();
	Writes.InitializeModel();
	Writes.OpenBracket(FText::FromString(TEXT("a test's clip")), /*bShouldTransact=*/false);
	Writes.SetFrameRate(Made, /*bShouldTransact=*/false);
	Writes.SetNumberOfFrames(FFrameNumber(12), /*bShouldTransact=*/false);
	Writes.CloseBracket(/*bShouldTransact=*/false);
	TestTrue(TEXT("set-up: the engine packs what a script writes at another rate"), Clip->GetSamplingFrameRate() != Made);
	TestTrue(TEXT("**it says that it packs every picture**"), UCataclysmAnimationAuthoring::PackEveryPictureOf(Clip));
	TestTrue(TEXT("**and does**"), Clip->GetSamplingFrameRate() == Made);
	TestTrue(TEXT("the clip is as long as it was"), FMath::IsNearlyEqual(Clip->GetPlayLength(), 0.2f, 0.001f));
	return true;
}

#endif // WITH_AUTOMATION_TESTS
