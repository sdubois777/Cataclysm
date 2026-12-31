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
#include "AnimGraphNode_ComponentToLocalSpace.h"
#include "AnimGraphNode_CopyBone.h"
#include "AnimGraphNode_LayeredBoneBlend.h"
#include "AnimGraphNode_LinkedInputPose.h"
#include "AnimGraphNode_LocalToComponentSpace.h"
#include "AnimGraphNode_Mirror.h"
#include "AnimGraphNode_ModifyBone.h"
#include "AnimGraphNode_Root.h"
#include "AnimGraphNode_SaveCachedPose.h"
#include "AnimGraphNode_SequenceEvaluator.h"
#include "AnimGraphNode_Slot.h"
#include "AnimGraphNode_TwoBoneIK.h"
#include "AnimGraphNode_TwoWayBlend.h"
#include "AnimGraphNode_UseCachedPose.h"
#include "Character/CataclysmPlayerHandsAnimInstance.h"
#include "Engine/SkeletalMesh.h"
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

FString UCataclysmAnimationAuthoring::MakeTheHandsGraph(UAnimBlueprint* Blueprint, USkeletalMesh* Body, UAnimSequence* Grip)
{
	using namespace CataclysmAnimationAuthoring;

	if (!Blueprint || !Body || !Grip || !Body->GetSkeleton())
	{
		return TEXT("a Blueprint, a body with a skeleton and a grip are needed");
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
	TArray<UAnimGraphNode_Root*> Outs;
	Graph->GetNodesOfClass(Outs);
	UEdGraphPin* const Out = Outs.Num() == 1 ? PosePin(Outs[0], EGPD_Input) : nullptr;
	if (!Out || !Out->LinkedTo.IsEmpty())
	{
		return TEXT("one output pose with nothing joined to it is expected: a Blueprint just made");
	}
	const int32 Y = Outs[0]->NodePosY;
	int32 X = Outs[0]->NodePosX - 6000;
	const auto Next = [&X] { return X += 300; };
	int32 Joined = 0;
	FString Refused;
	const auto Joins = [Graph, &Joined, &Refused](UEdGraphPin* From, UEdGraphPin* To)
	{
		++Joined;
		if (Refused.IsEmpty() && !Join(Graph, From, To))
		{
			Refused = FString::Printf(TEXT("connection %d was refused (%s to %s)"), Joined, From ? *From->GetName() : TEXT("no pin"), To ? *To->GetName() : TEXT("no pin"));
		}
	};
	const auto Number = [Graph, &Joins, Y](const FName Variable, const int32 AtX, UEdGraphPin* To)
	{
		UK2Node_VariableGet* const Get = Add<UK2Node_VariableGet>(Graph, AtX, Y + 300, [Variable](UK2Node_VariableGet* Node) { Node->VariableReference.SetSelfMember(Variable); });
		Joins(Get->FindPin(Variable), To);
	};

	// WHAT THE BODY'S OWN BLUEPRINT MADE comes in here: a mesh's post-process Blueprint is given it as its input pose.
	UAnimGraphNode_LinkedInputPose* const In = Add<UAnimGraphNode_LinkedInputPose>(
		Graph, Next(), Y, [](UAnimGraphNode_LinkedInputPose* Node) { Node->Node.Name = FAnimNode_LinkedInputPose::DefaultInputPoseName; });
	UEdGraphPin* Pose = PosePin(In, EGPD_Output);

	// THE FINGERS OF EACH HAND, from each finger's first bone outwards.
	const TPair<TCHAR, FName> Hands[] = {TPair<TCHAR, FName>(TEXT('r'), UCataclysmPlayerHandsAnimInstance::GripRightVariable),
										 TPair<TCHAR, FName>(TEXT('l'), UCataclysmPlayerHandsAnimInstance::GripLeftVariable)};
	for (const TPair<TCHAR, FName>& Hand : Hands)
	{
		const TCHAR Side = Hand.Key;
		UAnimGraphNode_SequenceEvaluator* const Closed =
			Add<UAnimGraphNode_SequenceEvaluator>(Graph, X, Y + 600, [Grip](UAnimGraphNode_SequenceEvaluator* Node) { Node->SetAnimationAsset(Grip); });
		UAnimGraphNode_LayeredBoneBlend* const Fingers = Add<UAnimGraphNode_LayeredBoneBlend>(
			Graph, Next(), Y,
			[Side](UAnimGraphNode_LayeredBoneBlend* Node)
			{
				for (const TCHAR* const Finger : {TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky")})
				{
					FBranchFilter One;
					One.BoneName = FName(*FString::Printf(TEXT("%s_01_%c"), Finger, Side));
					One.BlendDepth = 0;
					Node->Node.LayerSetup[0].BranchFilters.Add(One);
				}
			});
		Joins(Pose, Fingers->FindPin(TEXT("BasePose")));
		Joins(PosePin(Closed, EGPD_Output), Fingers->FindPin(TEXT("BlendPoses_0")));
		Number(Hand.Value, X - 200, Fingers->FindPin(TEXT("BlendWeights_0")));
		Pose = PosePin(Fingers, EGPD_Output);
	}

	// THE ARMS' BONES THAT LIE ELSEWHERE IN THIS BODY THAN IN THE MANNEQUIN, against the bone each hangs on.
	const FReferenceSkeleton& Own = Body->GetRefSkeleton();
	const FReferenceSkeleton& Like = Body->GetSkeleton()->GetReferenceSkeleton();
	TArray<TTuple<FName, FVector, FVector>> Arms;
	for (const TCHAR* const Bone : {TEXT("clavicle_l"), TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), TEXT("clavicle_r"), TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r")})
	{
		const int32 InOwn = Own.FindBoneIndex(Bone);
		const int32 InLike = Like.FindBoneIndex(Bone);
		if (InOwn == INDEX_NONE || InLike == INDEX_NONE)
		{
			return FString::Printf(TEXT("the body or its skeleton has no bone %s"), Bone);
		}
		const FVector Mine = Own.GetRefBonePose()[InOwn].GetLocation();
		const FVector Its = Like.GetRefBonePose()[InLike].GetLocation();
		if (!Mine.Equals(Its, 0.001))
		{
			Arms.Emplace(FName(Bone), Mine, Its);
		}
	}
	const auto Then = [&Pose, &Joins](UEdGraphNode* Node)
	{
		Joins(Pose, PosePin(Node, EGPD_Input));
		Pose = PosePin(Node, EGPD_Output);
	};
	const auto LaidAt = [Graph, &Next, Y](const FName Bone, const FVector& Where)
	{
		return Add<UAnimGraphNode_ModifyBone>(Graph, Next(), Y,
											  [Bone, Where](UAnimGraphNode_ModifyBone* Node)
											  {
												  Node->Node.BoneToModify = FBoneReference(Bone);
												  Node->Node.Translation = Where;
												  Node->Node.TranslationMode = BMM_Replace;
												  Node->Node.TranslationSpace = BCS_ParentBoneSpace;
												  Node->Node.RotationMode = BMM_Ignore;
												  Node->Node.ScaleMode = BMM_Ignore;
											  });
	};
	const auto Kept = [Graph, &Next, Y](const TCHAR* const Hand, const TCHAR* const On)
	{
		return Add<UAnimGraphNode_CopyBone>(Graph, Next(), Y,
											[Hand, On](UAnimGraphNode_CopyBone* Node)
											{
												Node->Node.SourceBone = FBoneReference(Hand);
												Node->Node.TargetBone = FBoneReference(On);
												Node->Node.bCopyTranslation = true;
												Node->Node.bCopyRotation = true;
												Node->Node.bCopyScale = false;
												Node->Node.ControlSpace = BCS_ComponentSpace;
											});
	};
	// THE LEFT HAND'S PLACE IS KEPT AS THE WEAPON SEES IT: on `ik_hand_l`, which hangs on `ik_hand_gun`, which is laid on the right
	// hand. Whatever turns the arms afterwards, the place goes with the right hand and what it holds. (Kept in the body's space and
	// moved by what the right hand lay off, it was 2 to 15 cm off as soon as the stance turned an arm: the film of 2026-12-31, 03:58.)
	const int32 KeptOn = Like.FindBoneIndex(TEXT("ik_hand_l"));
	if (KeptOn == INDEX_NONE || Like.GetBoneName(Like.GetParentIndex(KeptOn)) != FName(TEXT("ik_hand_gun")))
	{
		return TEXT("the skeleton's ik_hand_l does not hang on ik_hand_gun");
	}
	Then(Add<UAnimGraphNode_LocalToComponentSpace>(Graph, Next(), Y, [](UAnimGraphNode_LocalToComponentSpace*) {}));
	for (const TTuple<FName, FVector, FVector>& Arm : Arms)
	{
		Then(LaidAt(Arm.Get<0>(), Arm.Get<2>()));
	}
	Then(Kept(TEXT("hand_r"), TEXT("ik_hand_gun")));
	Then(Kept(TEXT("hand_l"), TEXT("ik_hand_l")));
	for (const TTuple<FName, FVector, FVector>& Arm : Arms)
	{
		Then(LaidAt(Arm.Get<0>(), Arm.Get<1>()));
	}

	// HOW THE BODY STANDS: each turn added to its bone's own, about the bone's joint and in the body's directions.
	for (const TPair<FName, FName>& Turned : UCataclysmPlayerHandsAnimInstance::StanceBones())
	{
		UAnimGraphNode_ModifyBone* const Turns = Add<UAnimGraphNode_ModifyBone>(Graph, Next(), Y,
																			   [Bone = Turned.Key](UAnimGraphNode_ModifyBone* Node)
																			   {
																				   Node->Node.BoneToModify = FBoneReference(Bone);
																				   Node->Node.TranslationMode = BMM_Ignore;
																				   Node->Node.RotationMode = BMM_Additive;
																				   Node->Node.RotationSpace = BCS_ComponentSpace;
																				   Node->Node.ScaleMode = BMM_Ignore;
																			   });
		Then(Turns);
		Number(Turned.Value, X - 200, Turns->FindPin(TEXT("Rotation")));
	}

	// THE RIGHT HAND AS IT NOW IS takes the kept place along, and the left arm reaches it.
	Then(Kept(TEXT("hand_r"), TEXT("ik_hand_gun")));
	UAnimGraphNode_TwoBoneIK* const Reaches = Add<UAnimGraphNode_TwoBoneIK>(Graph, Next(), Y,
																		   [](UAnimGraphNode_TwoBoneIK* Node)
																		   {
																			   FAnimNode_TwoBoneIK& Does = Node->Node;
																			   Does.IKBone = FBoneReference(TEXT("hand_l"));
																			   Does.EffectorLocationSpace = BCS_BoneSpace;
																			   Does.EffectorTarget = FBoneSocketTarget(TEXT("ik_hand_l"));
																			   Does.EffectorLocation = FVector::ZeroVector;
																			   // THE ELBOW KEEPS ITS SIDE: it bends towards where it is.
																			   Does.JointTargetLocationSpace = BCS_BoneSpace;
																			   Does.JointTarget = FBoneSocketTarget(TEXT("lowerarm_l"));
																			   Does.JointTargetLocation = FVector::ZeroVector;
																			   Does.bAllowStretching = false;
																			   Does.bTakeRotationFromEffectorSpace = false;
																			   Does.bMaintainEffectorRelRot = false;
																		   });
	Then(Reaches);
	Number(UCataclysmPlayerHandsAnimInstance::BothHandsVariable, X - 200, Reaches->FindPin(TEXT("Alpha")));
	Then(Add<UAnimGraphNode_ComponentToLocalSpace>(Graph, Next(), Y, [](UAnimGraphNode_ComponentToLocalSpace*) {}));
	Joins(Pose, Out);
	if (!Refused.IsEmpty())
	{
		return Refused;
	}
	FBlueprintEditorUtils::MarkBlueprintAsStructurallyModified(Blueprint);
	FKismetEditorUtilities::CompileBlueprint(Blueprint);
	return Blueprint->Status == BS_Error ? TEXT("it did not compile; the log says why") : FString();
}
