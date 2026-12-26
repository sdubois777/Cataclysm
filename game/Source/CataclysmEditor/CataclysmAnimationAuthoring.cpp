// Copyright Stephen Dubois. All Rights Reserved.

#include "CataclysmAnimationAuthoring.h"

#include "Animation/AnimBlueprint.h"
#include "Animation/AnimData/IAnimationDataController.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationSettings.h"
#include "Animation/MirrorDataTable.h"
#include "Animation/Skeleton.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_Mirror.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "EdGraph/EdGraph.h"
#include "EdGraph/EdGraphPin.h"
#include "EdGraphSchema_K2.h"
#include "K2Node_VariableGet.h"
#include "Kismet2/BlueprintEditorUtils.h"
#include "Kismet2/KismetEditorUtilities.h"
#include "Misc/PackageName.h"
#include "UObject/Package.h"

const FName UCataclysmAnimationAuthoring::UpperBodyBone(TEXT("spine_01"));
const FName UCataclysmAnimationAuthoring::LeftHandSlot(TEXT("LeftHandSlot"));

namespace CataclysmAnimationAuthoring
{
	/** The variable of `ABP_Unarmed` that says the character walks: it has speed on the ground and is pushed by input. */
	const FName WalksVariable(TEXT("ShouldMove"));

	/** The one pose pin of a node that goes the given way. Null when it has none or several. */
	UEdGraphPin* PosePin(const UEdGraphNode* Node, EEdGraphPinDirection Way)
	{
		UEdGraphPin* Found = nullptr;
		for (UEdGraphPin* Pin : Node->Pins)
		{
			if (Pin->Direction == Way && Pin->PinType.PinCategory == UEdGraphSchema_K2::PC_Struct
				&& Pin->PinType.PinSubCategoryObject.IsValid()
				&& Pin->PinType.PinSubCategoryObject->GetName().Contains(TEXT("PoseLink")))
			{
				if (Found)
				{
					return nullptr;
				}
				Found = Pin;
			}
		}
		return Found;
	}

	/** A new node of `Graph`, set up by `SetUp` before its pins are made. */
	template <typename TNode, typename TSetUp>
	TNode* Add(UEdGraph* Graph, int32 X, int32 Y, TSetUp SetUp)
	{
		FGraphNodeCreator<TNode> Creator(*Graph);
		TNode* Node = Creator.CreateNode(/*bSelectNewNode=*/false);
		Node->NodePosX = X;
		Node->NodePosY = Y;
		SetUp(Node);
		Creator.Finalize();
		return Node;
	}

	/** Joins two pins through the graph's own rules. False when either is missing or the rules refuse. */
	bool Join(UEdGraph* Graph, UEdGraphPin* From, UEdGraphPin* To)
	{
		return From && To && Graph->GetSchema()->TryCreateConnection(From, To);
	}
}

UMirrorDataTable* UCataclysmAnimationAuthoring::MakeMirrorTable(USkeleton* Skeleton, const FString& PackagePath)
{
	UPackage* const Package = Skeleton ? CreatePackage(*PackagePath) : nullptr;
	if (!Package)
	{
		return nullptr;
	}
	UMirrorDataTable* const Table = NewObject<UMirrorDataTable>(Package, *FPackageName::GetShortName(PackagePath),
																RF_Public | RF_Standalone | RF_Transactional);
	Table->RowStruct = FMirrorTableRow::StaticStruct();
	Table->Skeleton = Skeleton;
	Table->MirrorAxis = EAxis::X;
	Table->MirrorFindReplaceExpressions = GetDefault<UAnimationSettings>()->MirrorFindReplaceExpressions;
	Table->UpdateFromFindReplaceExpressions(UMirrorDataTable::FFindReplaceOptions::AddMissingOnly());
	FAssetRegistryModule::AssetCreated(Table);
	Package->MarkPackageDirty();
	return Table;
}

bool UCataclysmAnimationAuthoring::PackEveryPictureOf(UAnimSequence* Clip)
{
	if (!Clip || !Clip->GetDataModel())
	{
		return false;
	}
	if (Clip->GetSamplingFrameRate() != Clip->GetDataModel()->GetFrameRate())
	{
		Clip->GetController().NotifyPopulated();
		Clip->MarkPackageDirty();
	}
	return Clip->GetSamplingFrameRate() == Clip->GetDataModel()->GetFrameRate();
}

bool UCataclysmAnimationAuthoring::WaitUntilItIsPacked(UAnimSequence* Clip)
{
	if (!Clip)
	{
		return false;
	}
	Clip->CacheDerivedDataForCurrentPlatform();
	return Clip->IsCompressedDataValid();
}

FString UCataclysmAnimationAuthoring::LetTheLegsWalkUnderTheSlot(UAnimBlueprint* Blueprint, UMirrorDataTable* Mirror)
{
	using namespace CataclysmAnimationAuthoring;

	if (!Blueprint)
	{
		return TEXT("no animation Blueprint was given");
	}
	UEdGraph* Graph = nullptr;
	for (UEdGraph* Each : Blueprint->FunctionGraphs)
	{
		if (Each && Each->GetFName() == UEdGraphSchema_K2::GN_AnimGraph)
		{
			Graph = Each;
		}
	}
	if (!Graph)
	{
		return TEXT("it has no AnimGraph");
	}
	TArray<UAnimGraphNode_Slot*> Slots;
	Graph->GetNodesOfClass(Slots);
	TArray<UAnimGraphNode_LayeredBoneBlend*> Layers;
	Graph->GetNodesOfClass(Layers);
	if (Slots.Num() != 1 || !Layers.IsEmpty())
	{
		return FString::Printf(TEXT("one slot and no layered blend are expected; it has %d and %d"), Slots.Num(), Layers.Num());
	}
	UAnimGraphNode_Slot* const Slot = Slots[0];
	UEdGraphPin* const SlotIn = PosePin(Slot, EGPD_Input);
	UEdGraphPin* const SlotOut = PosePin(Slot, EGPD_Output);
	if (!SlotIn || !SlotOut || SlotIn->LinkedTo.Num() != 1 || SlotOut->LinkedTo.Num() != 1)
	{
		return TEXT("the slot is not joined to one node before it and one after it");
	}
	UEdGraphPin* const Walk = SlotIn->LinkedTo[0];
	UEdGraphPin* const Rest = SlotOut->LinkedTo[0];
	SlotIn->BreakAllPinLinks();
	SlotOut->BreakAllPinLinks();

	const int32 X = Slot->NodePosX;
	const int32 Y = Slot->NodePosY + 400;
	const auto Keep = [Graph, X, Y](const TCHAR* Name, int32 Row)
	{
		return Add<UAnimGraphNode_SaveCachedPose>(Graph, X, Y + Row * 150,
												  [Name](UAnimGraphNode_SaveCachedPose* Node) { Node->CacheName = Name; });
	};
	const auto Use = [Graph, X, Y](UAnimGraphNode_SaveCachedPose* Kept, int32 Column, int32 Row)
	{
		return PosePin(Add<UAnimGraphNode_UseCachedPose>(
						   Graph, X + Column * 300, Y + Row * 150,
						   [Kept](UAnimGraphNode_UseCachedPose* Node) { Node->SaveCachedPoseNode = Kept; }),
					   EGPD_Output);
	};
	UAnimGraphNode_SaveCachedPose* const WalkKept = Keep(TEXT("TheWalk"), 0);
	UAnimGraphNode_SaveCachedPose* const ClipKept = Keep(TEXT("TheClip"), 1);

	// THE LEGS AND THE HIPS: the clip's when standing, the walk's when walking.
	UAnimGraphNode_TwoWayBlend* const Legs = Add<UAnimGraphNode_TwoWayBlend>(
		Graph, X + 600, Y,
		[](UAnimGraphNode_TwoWayBlend* Node)
		{
			Node->BlendNode.AlphaInputType = EAnimAlphaInputType::Bool;
			Node->BlendNode.AlphaBoolBlend.BlendInTime = BlendSeconds;
			Node->BlendNode.AlphaBoolBlend.BlendOutTime = BlendSeconds;
		});
	UK2Node_VariableGet* const Walks = Add<UK2Node_VariableGet>(
		Graph, X + 300, Y + 450,
		[](UK2Node_VariableGet* Node) { Node->VariableReference.SetSelfMember(WalksVariable); });

	// THE RUNNING LEGS TURN WITH THE CLIP. Its root says how far the whole body has turned (`tools/own_movements.py`, `the_root_takes`), so the walk is laid
	// under that root and everything below keeps the walk's own bend. Before, a full turn of a running player was made at the waist alone.
	UAnimGraphNode_LayeredBoneBlend* const TurnedWalk = Add<UAnimGraphNode_LayeredBoneBlend>(
		Graph, X + 450, Y + 250,
		[](UAnimGraphNode_LayeredBoneBlend* Node)
		{
			const auto Filter = [Node](const TCHAR* Bone, int32 Depth)
			{
				FBranchFilter One;
				One.BoneName = Bone;
				One.BlendDepth = Depth;
				Node->Node.LayerSetup[0].BranchFilters.Add(One);
			};
			Filter(TEXT("root"), 0);
			// -1 LEAVES A BRANCH OUT. These three hang from the root and carry all that walks.
			Filter(TEXT("pelvis"), -1);
			Filter(TEXT("ik_foot_root"), -1);
			Filter(TEXT("ik_hand_root"), -1);
		});

	// THE UPPER BODY: always the clip's.
	UAnimGraphNode_LayeredBoneBlend* const Layer = Add<UAnimGraphNode_LayeredBoneBlend>(
		Graph, X + 900, Y,
		[](UAnimGraphNode_LayeredBoneBlend* Node)
		{
			FBranchFilter Upper;
			Upper.BoneName = UpperBodyBone;
			Upper.BlendDepth = 0;
			Node->Node.LayerSetup[0].BranchFilters.Add(Upper);
			Node->Node.bMeshSpaceRotationBlend = true;
		});

	// THE LEFT HAND'S SLOT, between two mirrors.
	UEdGraphPin* Clip = SlotOut;
	if (Mirror)
	{
		const auto Turn = [Graph, X, Y, Mirror](int32 Column)
		{
			return Add<UAnimGraphNode_Mirror>(Graph, X + Column * 300, Y - 250,
											  [Mirror](UAnimGraphNode_Mirror* Node) { Node->Node.SetMirrorDataTable(Mirror); });
		};
		UAnimGraphNode_Mirror* const Over = Turn(1);
		UAnimGraphNode_Slot* const Left = Add<UAnimGraphNode_Slot>(
			Graph, X + 600, Y - 250, [](UAnimGraphNode_Slot* Node) { Node->Node.SlotName = LeftHandSlot; });
		UAnimGraphNode_Mirror* const Back = Turn(3);
		if (!Join(Graph, SlotOut, PosePin(Over, EGPD_Input)) || !Join(Graph, PosePin(Over, EGPD_Output), PosePin(Left, EGPD_Input))
			|| !Join(Graph, PosePin(Left, EGPD_Output), PosePin(Back, EGPD_Input)))
		{
			return TEXT("the left hand's slot could not be joined between its two mirrors");
		}
		Clip = PosePin(Back, EGPD_Output);
	}

	const TPair<UEdGraphPin*, UEdGraphPin*> Joins[] = {
		{Walk, PosePin(WalkKept, EGPD_Input)},
		{Use(WalkKept, -1, 2), SlotIn},
		{Clip, PosePin(ClipKept, EGPD_Input)},
		{Use(ClipKept, 1, 0), Legs->FindPin(TEXT("A"))},
		{Use(WalkKept, 1, 1), TurnedWalk->FindPin(TEXT("BasePose"))},
		{Use(ClipKept, 1, 4), TurnedWalk->FindPin(TEXT("BlendPoses_0"))},
		{PosePin(TurnedWalk, EGPD_Output), Legs->FindPin(TEXT("B"))},
		{Walks->FindPin(WalksVariable), Legs->FindPin(TEXT("bAlphaBoolEnabled"))},
		{PosePin(Legs, EGPD_Output), Layer->FindPin(TEXT("BasePose"))},
		{Use(ClipKept, 2, 2), Layer->FindPin(TEXT("BlendPoses_0"))},
		{PosePin(Layer, EGPD_Output), Rest},
	};
	int32 Number = 0;
	for (const TPair<UEdGraphPin*, UEdGraphPin*>& Each : Joins)
	{
		++Number;
		if (!Join(Graph, Each.Key, Each.Value))
		{
			return FString::Printf(TEXT("connection %d of %d was refused (%s to %s)"), Number, static_cast<int32>(UE_ARRAY_COUNT(Joins)),
								   Each.Key ? *Each.Key->GetName() : TEXT("no pin"),
								   Each.Value ? *Each.Value->GetName() : TEXT("no pin"));
		}
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return Blueprint->Status == BS_Error ? TEXT("it did not compile; the log says why") : FString();
}
