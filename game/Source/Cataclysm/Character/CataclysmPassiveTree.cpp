// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmPassiveTree.h"
#include "Character/CataclysmCharacterCreation.h"
// For the budget of 230 that `DescribePoints` prints.
#include "Character/CataclysmPassivePoints.h"
// For the one table of condition and scale names both authored sources read
// through, rather than a chain of comparisons kept in this file. Issue #1581.
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "Data/CataclysmDataRows.h"
// For the stat Unbroken Chain's marked rows name, and the stack key the builder gives a copied row.
#include "AbilitySystem/CataclysmFervour.h"
#include "Items/CataclysmItem.h"
#include "Cataclysm.h"
#include "Engine/DataTable.h"

const FString UCataclysmPassiveTree::BasicKind = TEXT("basic");
const FString UCataclysmPassiveTree::KeystoneKind = TEXT("keystone");
const FString UCataclysmPassiveTree::CapstoneKind = TEXT("capstone");

namespace
{
	const TCHAR* NodeAssetPath = TEXT("/Game/Data/DT_PassiveNodes.DT_PassiveNodes");
	const TCHAR* EdgeAssetPath = TEXT("/Game/Data/DT_PassiveEdges.DT_PassiveEdges");
	const TCHAR* EffectAssetPath =
		TEXT("/Game/Data/DT_PassiveEffects.DT_PassiveEffects");

	/**
	 * Kept alive deliberately, the same way the class stat table is. Nothing
	 * else references the asset, so garbage collection would otherwise be free
	 * to take it back and the next question would pay the load again.
	 */
	TWeakObjectPtr<const UDataTable> CachedNodes;
	TWeakObjectPtr<const UDataTable> CachedEdges;
	TWeakObjectPtr<const UDataTable> CachedEffects;

	/** See `UCataclysmPassiveTree::SetEffectTableForTests`. Unset in play, always. */
	TWeakObjectPtr<const UDataTable> PassiveEffectTableSetForTests;

	const UDataTable* LoadAndKeep(const TCHAR* Path,
								  TWeakObjectPtr<const UDataTable>& Cache)
	{
		if (Cache.IsValid())
		{
			return Cache.Get();
		}

		const UDataTable* Table = LoadObject<UDataTable>(nullptr, Path);
		if (Table)
		{
			const_cast<UDataTable*>(Table)->AddToRoot();
			Cache = Table;
		}
		return Table;
	}

	/** Every row of the node table, or nothing. */
	void ForEachNode(const UDataTable* Table,
					 const TFunctionRef<void(FName, const FCataclysmPassiveNodeRow&)>& Visit)
	{
		if (!Table)
		{
			return;
		}

		for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
		{
			if (const FCataclysmPassiveNodeRow* Row =
					reinterpret_cast<const FCataclysmPassiveNodeRow*>(Pair.Value))
			{
				Visit(Pair.Key, *Row);
			}
		}
	}

	/** A comma-separated tag list, trimmed, with empties dropped. */
	TArray<FString> SplitTags(const FString& Text)
	{
		TArray<FString> Parts;
		Text.ParseIntoArray(Parts, TEXT(","), /*InCullEmpty=*/true);
		for (FString& Part : Parts)
		{
			Part.TrimStartAndEndInline();
		}
		Parts.RemoveAll([](const FString& Part) { return Part.IsEmpty(); });
		return Parts;
	}

	/** Every row of the edge table, or nothing. */
	void ForEachEdge(const UDataTable* Table,
					 const TFunctionRef<void(const FCataclysmPassiveEdgeRow&)>& Visit)
	{
		if (!Table)
		{
			return;
		}

		for (const TPair<FName, uint8*>& Pair : Table->GetRowMap())
		{
			if (const FCataclysmPassiveEdgeRow* Row =
					reinterpret_cast<const FCataclysmPassiveEdgeRow*>(Pair.Value))
			{
				Visit(*Row);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// The allocation
// ---------------------------------------------------------------------------

int32 FCataclysmPassiveAllocation::Total() const
{
	int32 Sum = 0;
	for (const FCataclysmSpentNode& Spent : Nodes)
	{
		Sum += Spent.Points;
	}
	return Sum;
}

int32 FCataclysmPassiveAllocation::PointsIn(FName Node) const
{
	for (const FCataclysmSpentNode& Spent : Nodes)
	{
		if (Spent.Node == Node)
		{
			return Spent.Points;
		}
	}
	return 0;
}

int32 FCataclysmPassiveAllocation::ChosenOptionIn(FName Node) const
{
	for (const FCataclysmSpentNode& Spent : Nodes)
	{
		if (Spent.Node == Node)
		{
			return Spent.ChosenOption;
		}
	}
	return 0;
}

void FCataclysmPassiveAllocation::Add(FName Node, int32 Points)
{
	for (FCataclysmSpentNode& Spent : Nodes)
	{
		if (Spent.Node == Node)
		{
			Spent.Points += Points;
			return;
		}
	}

	FCataclysmSpentNode& Added = Nodes.AddDefaulted_GetRef();
	Added.Node = Node;
	Added.Points = Points;
}

void FCataclysmPassiveAllocation::SetChosenOption(FName Node, int32 Option)
{
	for (FCataclysmSpentNode& Spent : Nodes)
	{
		if (Spent.Node == Node)
		{
			Spent.ChosenOption = Option;
			return;
		}
	}

	// AN ENTRY WITH NO POINTS, deliberately. Choosing a capstone's option and
	// putting the point in are two separate acts and either may come first, so
	// the entry has to be able to exist holding only one of them.
	FCataclysmSpentNode& Added = Nodes.AddDefaulted_GetRef();
	Added.Node = Node;
	Added.ChosenOption = Option;
}

// ---------------------------------------------------------------------------
// Reading the tables
// ---------------------------------------------------------------------------

const UDataTable* UCataclysmPassiveTree::LoadNodeTable()
{
	return LoadAndKeep(NodeAssetPath, CachedNodes);
}

const UDataTable* UCataclysmPassiveTree::LoadEdgeTable()
{
	return LoadAndKeep(EdgeAssetPath, CachedEdges);
}

const UDataTable* UCataclysmPassiveTree::LoadEffectTable()
{
	// A TABLE A TEST SET WINS WHILE IT IS SET. See `SetEffectTableForTests`.
	if (const UDataTable* ForTests = PassiveEffectTableSetForTests.Get())
	{
		return ForTests;
	}
	return LoadAndKeep(EffectAssetPath, CachedEffects);
}

void UCataclysmPassiveTree::SetEffectTableForTests(const UDataTable* Table)
{
	PassiveEffectTableSetForTests = Table;
}

TArray<FString> UCataclysmPassiveTree::TreeNames(const UDataTable* NodeTable)
{
	TSet<FString> Seen;
	ForEachNode(NodeTable, [&Seen](FName, const FCataclysmPassiveNodeRow& Row)
	{
		if (!Row.Tree.IsEmpty())
		{
			Seen.Add(Row.Tree);
		}
	});

	// GATHERED AND SORTED, NOT TAKEN IN ROW ORDER. A DataTable keeps its rows in
	// a TMap and that order is an implementation detail, so a screen listing the
	// trees would otherwise show them in a different order after a re-import.
	// `UCataclysmClassStats::ClassNames` does the same for the same reason.
	TArray<FString> Out = Seen.Array();
	Out.Sort();
	return Out;
}

TArray<FName> UCataclysmPassiveTree::NodesIn(const UDataTable* NodeTable,
											 const FString& Tree)
{
	TArray<TPair<FName, const FCataclysmPassiveNodeRow*>> Found;
	ForEachNode(NodeTable, [&](FName Key, const FCataclysmPassiveNodeRow& Row)
	{
		if (Row.Tree == Tree)
		{
			Found.Add({Key, &Row});
		}
	});

	Found.Sort([](const TPair<FName, const FCataclysmPassiveNodeRow*>& Left,
				  const TPair<FName, const FCataclysmPassiveNodeRow*>& Right)
	{
		// TOP TO BOTTOM, THEN LEFT TO RIGHT, THEN BY ROW NAME. The third is not
		// decoration: without it two nodes at the same point on the canvas would
		// order differently between runs, and the six trees each stack several
		// nodes on one vertical line.
		if (Left.Value->PositionY != Right.Value->PositionY)
		{
			return Left.Value->PositionY < Right.Value->PositionY;
		}
		if (Left.Value->PositionX != Right.Value->PositionX)
		{
			return Left.Value->PositionX < Right.Value->PositionX;
		}
		return Left.Key.LexicalLess(Right.Key);
	});

	TArray<FName> Out;
	Out.Reserve(Found.Num());
	for (const TPair<FName, const FCataclysmPassiveNodeRow*>& Each : Found)
	{
		Out.Add(Each.Key);
	}
	return Out;
}

TArray<TPair<FName, FName>> UCataclysmPassiveTree::EdgesIn(
	const UDataTable* EdgeTable, const FString& Tree)
{
	TArray<TPair<FName, FName>> Out;
	ForEachEdge(EdgeTable, [&](const FCataclysmPassiveEdgeRow& Edge)
	{
		if (Edge.Tree == Tree)
		{
			Out.Add({FName(*Edge.Source), FName(*Edge.Target)});
		}
	});

	Out.Sort([](const TPair<FName, FName>& Left, const TPair<FName, FName>& Right)
	{
		if (Left.Key != Right.Key)
		{
			return Left.Key.LexicalLess(Right.Key);
		}
		return Left.Value.LexicalLess(Right.Value);
	});
	return Out;
}

const FCataclysmPassiveNodeRow* UCataclysmPassiveTree::FindNode(
	const UDataTable* NodeTable, FName Node)
{
	if (!NodeTable || Node.IsNone())
	{
		return nullptr;
	}

	return NodeTable->FindRow<FCataclysmPassiveNodeRow>(
		Node, TEXT("UCataclysmPassiveTree::FindNode"), /*bWarnIfMissing=*/false);
}

int32 UCataclysmPassiveTree::ReturnPointsOfRetiredNodes(const UDataTable* NodeTable,
														  FCataclysmPassiveAllocation& Allocation)
{
	// NO TABLE, OR A TABLE WITH NO ROWS: NOTHING IS RETURNED. Against an empty table every node would read as retired
	// and the whole allocation would be forgotten on load. A table loads with no rows when its asset fails to read them,
	// and nothing in the load path stops that.
	if (NodeTable == nullptr || NodeTable->GetRowMap().Num() == 0)
	{
		return 0;
	}

	int32 Returned = 0;
	Allocation.Nodes.RemoveAll([NodeTable, &Returned](const FCataclysmSpentNode& Spent)
	{
		if (FindNode(NodeTable, Spent.Node) != nullptr)
		{
			return false;
		}
		Returned += FMath::Max(0, Spent.Points);
		return true;
	});
	if (Allocation.ExtraOption > 0 && FindNode(NodeTable, Allocation.ExtraOptionNode) == nullptr)
	{
		Allocation.SetExtraOption(NAME_None, 0);
	}
	return Returned;
}

FString UCataclysmPassiveTree::TreeOf(const UDataTable* NodeTable, FName Node)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	return Row ? Row->Tree : FString();
}

int32 UCataclysmPassiveTree::SpentInTree(
	const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
	const FString& Tree)
{
	int32 Sum = 0;
	for (const FCataclysmSpentNode& Spent : Allocation.Nodes)
	{
		if (Spent.Points > 0 && TreeOf(NodeTable, Spent.Node) == Tree)
		{
			Sum += Spent.Points;
		}
	}
	return Sum;
}

bool UCataclysmPassiveTree::EdgesAllow(
	const UDataTable* NodeTable, const UDataTable* EdgeTable,
	const FCataclysmPassiveAllocation& Allocation, FName Node)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return false;
	}

	// A CAPSTONE HAS NO EDGES BY DESIGN, so asking about its edges must not be
	// the same as finding none unsatisfied. Whether it is open is its threshold's
	// question and is asked separately.
	if (Row->Kind == CapstoneKind)
	{
		return true;
	}

	const FString Key = Node.ToString();
	bool bAnyEdge = false;
	bool bAnySatisfied = false;

	ForEachEdge(EdgeTable, [&](const FCataclysmPassiveEdgeRow& Edge)
	{
		if (Edge.Target != Key)
		{
			return;
		}

		bAnyEdge = true;
		if (Allocation.PointsIn(FName(*Edge.Source)) >= Edge.RequiredPoints)
		{
			bAnySatisfied = true;
		}
	});

	// NO EDGE AT ALL MEANS OPEN, which is how a tree is started: each of the six
	// has exactly one such node and it is the one that unlocks the class
	// resource.
	//
	// ANY SATISFIED EDGE OPENS IT, NOT ALL OF THEM. Five nodes, all in the
	// Berserker tree, have two incoming edges, and two edges into one node are two routes
	// to it rather than two requirements. Reading it as "all" would make those
	// five need both parents, which nothing in the design asks for and which can
	// make a node unreachable.
	return !bAnyEdge || bAnySatisfied;
}

TArray<FString> UCataclysmPassiveTree::OptionNamesOf(
	const FCataclysmPassiveNodeRow& Row)
{
	return {Row.Option1Name, Row.Option2Name, Row.Option3Name};
}

TArray<FString> UCataclysmPassiveTree::OptionDescriptionsOf(
	const FCataclysmPassiveNodeRow& Row)
{
	return {Row.Option1Description, Row.Option2Description,
			Row.Option3Description};
}

FString UCataclysmPassiveTree::ShortDescriptionOf(const UDataTable* NodeTable,
												  FName Node,
												  const UDataTable* EffectTable)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString();
	}

	FString Text = Row->Description;
	if (Row->Kind != CapstoneKind)
	{
		// A NODE WITH NO ROW SAYS SO, when the caller hands over the table to ask. The War vow options' second slice.
		return EffectTable && !HasEffectRows(EffectTable, Node) ? MarkedNotBuiltYet(Text) : Text;
	}

	// THE THREE NAMES ON THE SAME LINE, AND NOT WHAT THEY DO. Issue #1078. A
	// capstone's own description names none of its options, so a player reading
	// it learns only that a permanent decision exists somewhere. The names are
	// short enough to sit beside it; the sentences are not, and this text is
	// what decides how much of the screen is left for the tree.
	const TArray<FString> Names = OptionNamesOf(*Row);
	TArray<FString> Offered;
	for (int32 Option = 1; Option <= CapstoneOptions; ++Option)
	{
		const int32 Index = Option - 1;
		if (Names.IsValidIndex(Index) && !Names[Index].IsEmpty())
		{
			// AND AN OPTION WITH NO ROW SAYS SO, beside its name. The War vow options' second slice, 2026-11-25.
			const FString Named = FString::Printf(TEXT("%d %s"), Option, *Names[Index]);
			Offered.Add(EffectTable && !HasEffectRows(EffectTable, Node, Option) ? MarkedNotBuiltYet(Named) : Named);
		}
	}

	if (Offered.Num() > 0)
	{
		Text += FString::Printf(TEXT("    %s"),
								*FString::Join(Offered, TEXT("    ")));
	}

	return Text;
}

FString UCataclysmPassiveTree::FullDescriptionOf(const UDataTable* NodeTable,
												 FName Node,
												 const UDataTable* EffectTable)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString();
	}

	FString Text = Row->Description;
	if (Row->Kind != CapstoneKind)
	{
		// EVERY ORDINARY NODE SAYS WHAT IT DOES IN ITS OWN DESCRIPTION, which is
		// what this screen has always shown, and since 2026-11-25 that it does
		// nothing when it has no row.
		return EffectTable && !HasEffectRows(EffectTable, Node) ? MarkedNotBuiltYet(Text) : Text;
	}

	// A CAPSTONE'S DOES NOT. Issue #1076. "Unlocks at 25 points spent. Choose
	// one. The choice is permanent." names no option and describes none, so the
	// three are appended here from the columns that were carrying them unread.
	const TArray<FString> Names = OptionNamesOf(*Row);
	const TArray<FString> Descriptions = OptionDescriptionsOf(*Row);

	for (int32 Option = 1; Option <= CapstoneOptions; ++Option)
	{
		const int32 Index = Option - 1;
		if (!Names.IsValidIndex(Index) || Names[Index].IsEmpty())
		{
			// NOTHING IS WRITTEN FOR THIS ONE. A capstone may name no option at
			// all, as the Saboteur's four did until their options were written on
			// 2026-11-25 (issue #935), and printing an empty heading would suggest
			// there is something to read.
			continue;
		}

		// THE HEADING MARKED WHEN THE OPTION HAS NO ROW. The War vow options' second slice, 2026-11-25.
		const FString Named = FString::Printf(TEXT("%d  %s"), Option, *Names[Index]);
		Text += TEXT("\n\n");
		Text += EffectTable && !HasEffectRows(EffectTable, Node, Option) ? MarkedNotBuiltYet(Named) : Named;

		// A NAMED OPTION WITH NO DESCRIPTION SAYS SO. It cannot happen in the
		// six trees today and the alternative is a name followed by nothing,
		// which reads as a description that failed to load.
		const bool bDescribed = Descriptions.IsValidIndex(Index)
			&& !Descriptions[Index].IsEmpty();
		Text += bDescribed
			? FString::Printf(TEXT("\n%s"), *Descriptions[Index])
			: FString(TEXT("\n(nothing is written about what this does)"));
	}

	return Text;
}

bool UCataclysmPassiveTree::HasEffectRows(const UDataTable* EffectTable, FName Node, int32 Option)
{
	if (!EffectTable)
	{
		return false;
	}

	// THE TABLE WALKED ONCE, STOPPING AT THE FIRST ROW, rather than `EffectsFor`, which builds and sorts a map of every
	// node to answer for one. The screen asks this for every node it draws.
	const FString Wanted = Node.ToString();
	for (const TPair<FName, uint8*>& Each : EffectTable->GetRowMap())
	{
		const FCataclysmPassiveEffectRow* Effect = reinterpret_cast<const FCataclysmPassiveEffectRow*>(Each.Value);
		if (Effect && Effect->Option == Option && Effect->Node == Wanted)
		{
			return true;
		}
	}
	return false;
}

FString UCataclysmPassiveTree::MarkedNotBuiltYet(const FString& Name)
{
	return FString::Printf(TEXT("%s (not built yet: it does nothing)"), *Name);
}

FString UCataclysmPassiveTree::RefusalForSpending(
	const UDataTable* NodeTable, const UDataTable* EdgeTable,
	const FCataclysmPassiveAllocation& Allocation, FName Node,
	int32 PointsAvailable)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString::Printf(TEXT("%s is not a passive node."),
							   *Node.ToString());
	}

	// MORE SPENT THAN EARNED IS REFUSED WITH ITS OWN SENTENCE. Ruled 2026-10-09
	// (P3). The rule is the one below and needed no change: nothing may be
	// spent while the total is at or above the points earned. What changed is
	// that the total can now be ABOVE it, when gear that granted points has
	// come off, and "all of them spent" would not tell a player why.
	const int32 Idle = PointsAddingNothing(Allocation, PointsAvailable);
	if (Idle > 0)
	{
		return FString::Printf(
			TEXT("No passive points left. %d are spent and %d are earned, so %d "
				 "spent point%s nothing: gear that granted points is no longer "
				 "worn. Nothing can be spent until that gear is worn again or "
				 "%d more are earned."),
			Allocation.Total(), PointsAvailable, Idle,
			Idle == 1 ? TEXT(" adds") : TEXT("s add"), Idle + 1);
	}

	if (Allocation.Total() >= PointsAvailable)
	{
		return FString::Printf(
			TEXT("No passive points left. %d earned and all of them spent."),
			PointsAvailable);
	}

	if (Allocation.PointsIn(Node) >= Row->MaxPoints)
	{
		return FString::Printf(TEXT("%s is full at %d point%s."), *Row->NodeName,
							   Row->MaxPoints, Row->MaxPoints == 1 ? TEXT("") : TEXT("s"));
	}

	if (Row->Kind == CapstoneKind)
	{
		const int32 Spent = SpentInTree(NodeTable, Allocation, Row->Tree);
		if (Spent < Row->Threshold)
		{
			return FString::Printf(
				TEXT("%s opens at %d points spent in the %s tree. %d so far."),
				*Row->NodeName, Row->Threshold, *Row->Tree, Spent);
		}

		// A CAPSTONE MAY OFFER NONE, as the Saboteur's four did until their options
		// were written on 2026-11-25, while their descriptions said to choose one
		// of three. Taking a capstone that offers nothing would spend a point on a
		// choice that was never written. Issue #935.
		const TArray<FString> Options = OptionNamesOf(*Row);
		const bool bAnyOption = Options.ContainsByPredicate(
			[](const FString& Name) { return !Name.IsEmpty(); });
		if (!bAnyOption)
		{
			return FString::Printf(
				TEXT("%s offers no options to choose from, so it cannot be "
					 "taken. Issue #935."),
				*Row->NodeName);
		}

		if (Allocation.ChosenOptionIn(Node) <= 0)
		{
			return FString::Printf(TEXT("Choose one of %s's three options first."),
								   *Row->NodeName);
		}

		return FString();
	}

	if (!EdgesAllow(NodeTable, EdgeTable, Allocation, Node))
	{
		return FString::Printf(
			TEXT("%s is shut. Nothing leading to it is invested in far enough."),
			*Row->NodeName);
	}

	return FString();
}

bool UCataclysmPassiveTree::Spend(const UDataTable* NodeTable,
								  const UDataTable* EdgeTable,
								  FCataclysmPassiveAllocation& Allocation,
								  FName Node, int32 PointsAvailable,
								  FString& OutReason)
{
	OutReason = RefusalForSpending(NodeTable, EdgeTable, Allocation, Node,
								   PointsAvailable);
	if (!OutReason.IsEmpty())
	{
		return false;
	}

	Allocation.Add(Node, 1);
	return true;
}

FString UCataclysmPassiveTree::RefusalForChoosingOption(
	const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
	FName Node, int32 Option)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString::Printf(TEXT("%s is not a passive node."),
							   *Node.ToString());
	}

	if (Row->Kind != CapstoneKind)
	{
		return FString::Printf(TEXT("%s is not a capstone, so it offers no "
									"choice."), *Row->NodeName);
	}

	const TArray<FString> Options = OptionNamesOf(*Row);
	const bool bAnyOption = Options.ContainsByPredicate(
		[](const FString& Name) { return !Name.IsEmpty(); });
	if (!bAnyOption)
	{
		return FString::Printf(
			TEXT("%s offers no options at all. Issue #935."), *Row->NodeName);
	}

	if (Option < 1 || Option > CapstoneOptions)
	{
		return FString::Printf(TEXT("Choose 1, 2 or 3, not %d."), Option);
	}

	if (Options[Option - 1].IsEmpty())
	{
		return FString::Printf(TEXT("%s has no option %d."), *Row->NodeName,
							   Option);
	}

	// THE CHOICE IS PERMANENT AND THE DESIGN SAYS SO OUTRIGHT. Every capstone's
	// own description ends "The choice is permanent." Changing it is what the
	// Trainer's respec is for, which resets the whole tree rather than one node.
	const int32 Already = Allocation.ChosenOptionIn(Node);
	if (Already > 0 && Already != Option)
	{
		return FString::Printf(
			TEXT("%s is already committed to %s, and the choice is permanent. "
				 "The Trainer respecs the whole tree."),
			*Row->NodeName, *Options[Already - 1]);
	}

	// THE THRESHOLD IS CHECKED HERE TOO, so choosing cannot run ahead of the
	// tier being reached. Otherwise a player could decide all four capstones at
	// 25 points and spend into them later with no decision left to make.
	const int32 Spent = SpentInTree(NodeTable, Allocation, Row->Tree);
	if (Spent < Row->Threshold)
	{
		return FString::Printf(
			TEXT("%s opens at %d points spent in the %s tree. %d so far."),
			*Row->NodeName, Row->Threshold, *Row->Tree, Spent);
	}

	return FString();
}

bool UCataclysmPassiveTree::ChooseOption(const UDataTable* NodeTable,
										 FCataclysmPassiveAllocation& Allocation,
										 FName Node, int32 Option,
										 FString& OutReason)
{
	OutReason = RefusalForChoosingOption(NodeTable, Allocation, Node, Option);
	if (!OutReason.IsEmpty())
	{
		return false;
	}

	Allocation.SetChosenOption(Node, Option);
	return true;
}

bool UCataclysmPassiveTree::AwaitsAnOptionChoice(
	const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
	FName Node)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row || Row->Kind != CapstoneKind)
	{
		return false;
	}

	if (Allocation.ChosenOptionIn(Node) > 0)
	{
		// ALREADY DECIDED, AND PERMANENTLY. Every capstone's own description
		// ends "The choice is permanent", so there is nothing left to ask.
		return false;
	}

	if (SpentInTree(NodeTable, Allocation, Row->Tree) < Row->Threshold)
	{
		return false;
	}

	// AND IT HAS TO HAVE SOMETHING TO OFFER. A capstone may name no options at
	// all, as the Saboteur's four did until 2026-11-25 (issue #935), and
	// announcing a decision nobody wrote would send a player looking for three
	// names that do not exist.
	const TArray<FString> Options = OptionNamesOf(*Row);
	return Options.ContainsByPredicate(
		[](const FString& Name) { return !Name.IsEmpty(); });
}

FString UCataclysmPassiveTree::DescribeNode(
	const UDataTable* NodeTable, const UDataTable* EdgeTable,
	const FCataclysmPassiveAllocation& Allocation, FName Node,
	int32 PointsAvailable)
{
	const FCataclysmPassiveNodeRow* Row = FindNode(NodeTable, Node);
	if (!Row)
	{
		return FString();
	}

	const int32 Held = Allocation.PointsIn(Node);
	FString Line = FString::Printf(TEXT("%s    %d / %d"), *Row->NodeName, Held,
								   Row->MaxPoints);

	// AND HOW MANY OF THOSE ADD NOTHING, when more points are spent than earned
	// and this node is one that gives some up. Ruled 2026-10-09 (P6). Straight
	// after the count it qualifies, and before a capstone's option, which for a
	// capstone marked here is an option granting nothing until the point counts
	// again.
	const int32 Idle = PointsAddingNothingIn(Allocation, PointsAvailable, Node);
	if (Idle > 0)
	{
		Line += FString::Printf(TEXT("    %d of these add%s nothing"), Idle,
								Idle == 1 ? TEXT("s") : TEXT(""));
	}

	if (Row->Kind == CapstoneKind)
	{
		const int32 Chosen = Allocation.ChosenOptionIn(Node);
		if (Chosen >= 1 && Chosen <= CapstoneOptions)
		{
			Line += FString::Printf(TEXT("    %s"),
									*OptionNamesOf(*Row)[Chosen - 1]);
		}
	}

	// THE REFUSAL IS PART OF THE LINE RATHER THAN A SEPARATE TOOL TIP. What a
	// player needs to know about a shut node is why it is shut, and a node that
	// is full says so here instead, which is the same question answered.
	const FString Refusal = RefusalForSpending(NodeTable, EdgeTable, Allocation,
											   Node, PointsAvailable);
	if (!Refusal.IsEmpty())
	{
		Line += FString::Printf(TEXT("    %s"), *Refusal);
	}

	return Line;
}

bool UCataclysmPassiveTree::TreeIsReachable(const FString& Tree,
											const TArray<FName>& DamageTypes)
{
	const FName AsClass(*Tree);
	for (const FName& DamageType : DamageTypes)
	{
		if (UCataclysmCharacterCreation::ClassesFor(DamageType).Contains(AsClass))
		{
			return true;
		}
	}
	return false;
}

FString UCataclysmPassiveTree::ClassChosenFor(
	const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
	FName DamageType)
{
	const TArray<FName>& Classes = UCataclysmCharacterCreation::ClassesFor(DamageType);
	for (const FCataclysmSpentNode& Spent : Allocation.Nodes)
	{
		if (Spent.Points <= 0)
		{
			continue;
		}
		const FString Tree = TreeOf(NodeTable, Spent.Node);
		if (!Tree.IsEmpty() && Classes.Contains(FName(*Tree)))
		{
			return Tree;
		}
	}
	return FString();
}

FString UCataclysmPassiveTree::RefusalForClassChoice(
	const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
	const FString& Tree, const TArray<FName>& DamageTypes)
{
	const FName AsClass(*Tree);
	for (const FName& DamageType : DamageTypes)
	{
		if (!UCataclysmCharacterCreation::ClassesFor(DamageType).Contains(AsClass))
		{
			continue;
		}
		const FString Chosen = ClassChosenFor(NodeTable, Allocation, DamageType);
		if (!Chosen.IsEmpty() && Chosen != Tree)
		{
			return FString::Printf(
				TEXT("%s is your %s class. A respec frees the choice."),
				*Chosen, *DamageType.ToString());
		}
	}
	return FString();
}

FString UCataclysmPassiveTree::TreeToOpenOn(const UDataTable* NodeTable, const FCataclysmPassiveAllocation& Allocation,
										   const TArray<FName>& DamageTypes)
{
	const TArray<FString> Reachable = ReachableTrees(NodeTable, DamageTypes);
	for (const FString& Tree : Reachable)
	{
		for (const FName& DamageType : DamageTypes)
		{
			if (ClassChosenFor(NodeTable, Allocation, DamageType) == Tree)
			{
				return Tree;
			}
		}
	}
	if (Reachable.Num() > 0)
	{
		return Reachable[0];
	}
	// A TREE HOLDING POINTS, OR NONE: never the first tree of all, which the screen no longer lists (issue #2984).
	for (const FString& Tree : TreeNames(NodeTable))
	{
		if (SpentInTree(NodeTable, Allocation, Tree) > 0)
		{
			return Tree;
		}
	}
	return FString();
}

TArray<FString> UCataclysmPassiveTree::ListedTrees(const UDataTable* NodeTable,
												   const FCataclysmPassiveAllocation& Allocation,
												   const TArray<FName>& WornDamageTypes)
{
	TArray<FString> Out;
	for (const FString& Tree : TreeNames(NodeTable))
	{
		if (TreeIsReachable(Tree, WornDamageTypes) || SpentInTree(NodeTable, Allocation, Tree) > 0)
		{
			Out.Add(Tree);
		}
	}
	return Out;
}

TArray<FString> UCataclysmPassiveTree::ReachableTrees(
	const UDataTable* NodeTable, const TArray<FName>& DamageTypes)
{
	TArray<FString> Out;
	for (const FString& Tree : TreeNames(NodeTable))
	{
		if (TreeIsReachable(Tree, DamageTypes))
		{
			Out.Add(Tree);
		}
	}
	return Out;
}

TMap<FName, TArray<const FCataclysmPassiveEffectRow*>>
UCataclysmPassiveTree::EffectsByNode(const UDataTable* EffectTable)
{
	TMap<FName, TArray<const FCataclysmPassiveEffectRow*>> Out;
	if (!EffectTable)
	{
		return Out;
	}

	for (const TPair<FName, uint8*>& Row : EffectTable->GetRowMap())
	{
		const FCataclysmPassiveEffectRow* Effect =
			reinterpret_cast<const FCataclysmPassiveEffectRow*>(Row.Value);
		if (Effect && !Effect->Node.IsEmpty())
		{
			Out.FindOrAdd(FName(*Effect->Node)).Add(Effect);
		}
	}

	// SORTED BY STAT NAME, SO ONE NODE'S ROWS COME BACK IN THE SAME ORDER EVERY
	// TIME. A DataTable keeps its rows in a TMap and that order is a hash order.
	// Nothing here depends on the order -- the three buckets sum and multiply the
	// same either way -- but a caller reading a node's first effect should not
	// get a different answer depending on where a name happened to land.
	for (TPair<FName, TArray<const FCataclysmPassiveEffectRow*>>& Pair : Out)
	{
		Pair.Value.Sort([](const FCataclysmPassiveEffectRow& Left,
						   const FCataclysmPassiveEffectRow& Right)
		{
			return Left.Stat < Right.Stat;
		});
	}

	return Out;
}

TArray<const FCataclysmPassiveEffectRow*> UCataclysmPassiveTree::EffectsFor(
	const UDataTable* EffectTable, FName Node)
{
	const TMap<FName, TArray<const FCataclysmPassiveEffectRow*>> ByNode =
		EffectsByNode(EffectTable);
	if (const TArray<const FCataclysmPassiveEffectRow*>* Found = ByNode.Find(Node))
	{
		return *Found;
	}
	return {};
}

namespace
{
	/**
	 * Every effect row a passive allocation counts, with how many times its value is paid at the points its node
	 * holds.
	 *
	 * THE WALK `UCataclysmPassiveTree::AccumulateInto` AND `UCataclysmPassiveTree::EnchantmentRowsFor` SHARE, so the
	 * two make the same choices about the same nodes. The passive row port of 2026-11-24. The walk and its reasons
	 * are `AccumulateInto`'s, moved here unchanged apart from `PointsPaid`, which now holds the threshold rule.
	 */
	void ForEachCountedPassiveEffectRow(
		const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable, const UDataTable* EffectTable,
		const TArray<FName>& DamageTypes,
		const TFunctionRef<void(const FCataclysmPassiveEffectRow& Effect, FName Node, int32 Paid)>& Visit)
	{
		if (!NodeTable || !EffectTable)
		{
			return;
		}

		// WHICH TREES ARE DOING ANYTHING, ASKED ONCE. A character can have points in
		// several trees and the answer is the same for every node of a tree, so asking
		// per node would be the same question once for every node held.
		TMap<FString, bool> TreeIsOn;

		// EVERY EFFECT ROW GROUPED BY THE NODE IT IS ABOUT, BUILT ONCE. Issue #953.
		//
		// A KEYED LOOKUP CANNOT DO THIS ANY MORE. Until #953 the DataTable's row name
		// WAS the node name, so one FindRow answered the question. A node may now
		// have several rows -- the Masochist's starting node grants three Fervour
		// rates -- so the row names carry a `#1` suffix and the node is a column.
		// The table is read in full once here rather than scanned once per spent
		// node, which a character can have 230 of.
		const TMap<FName, TArray<const FCataclysmPassiveEffectRow*>> EffectsForNode =
			UCataclysmPassiveTree::EffectsByNode(EffectTable);

		for (const FCataclysmSpentNode& Spent : Allocation.Nodes)
		{
			if (Spent.Points <= 0)
			{
				continue;
			}

			const FCataclysmPassiveNodeRow* Node = UCataclysmPassiveTree::FindNode(NodeTable, Spent.Node);
			if (!Node)
			{
				// A NODE THE TABLE NO LONGER HAS. A saved allocation can name one
				// after a tree is re-authored, and skipping it is the only safe
				// answer: the points stay in the record and grant nothing.
				continue;
			}

			bool* Known = TreeIsOn.Find(Node->Tree);
			if (!Known)
			{
				Known = &TreeIsOn.Add(Node->Tree,
									  UCataclysmPassiveTree::TreeIsActive(Node->Tree, DamageTypes));
			}
			if (!*Known)
			{
				// THE PROJECT OWNER'S RULE OF 2026-08-25, doing its work. Points in
				// a tree no equipped weapon reaches stay spent and grant nothing
				// until a weapon carrying its damage type is worn again.
				continue;
			}

			const TArray<const FCataclysmPassiveEffectRow*>* Effects = EffectsForNode.Find(Spent.Node);
			if (!Effects)
			{
				// MOST NODES ARE HERE AND IT IS NOT A FAULT. A minority of the 293
				// have an authored effect; the rest are rule changes, resource
				// generation and behaviour that is not a stat modifier under any
				// authoring scheme. Issue #939.
				continue;
			}

			// WHICH OF A CAPSTONE'S THREE OPTIONS THIS CHARACTER TOOK. Issue #1029.
			// Read once per node rather than per row, because the answer is the same
			// for every row of a node. Zero for every node that is not a capstone,
			// and for a capstone whose choice has not been made yet.
			const int32 ChosenOption = Allocation.ChosenOptionIn(Spent.Node);

			// ALL OF THEM, NOT THE FIRST. A node granting two stats grants both.
			for (const FCataclysmPassiveEffectRow* Effect : *Effects)
			{
				// A ROW BELONGING TO AN OPTION APPLIES ONLY IF THAT OPTION WAS
				// TAKEN. Issue #1029. A capstone offers three choices and the player
				// keeps one for ever, so the rows for the two not taken must grant
				// nothing.
				//
				// AND A CAPSTONE WITH NO CHOICE MADE YET GRANTS NOTHING, which falls
				// out of the same comparison rather than needing a case of its own:
				// `ChosenOptionIn` answers 0 for such a node, and 0 is also what a
				// row that is not an option carries, so no option row can match it.
				//
				// A ROW WITH NO OPTION ALWAYS APPLIES, which is every row in the
				// trees but the capstones'. That is the branch this check has
				// to leave alone, and the one the test for it asserts first.
				if (Effect->Option != 0 && Effect->Option != ChosenOption)
				{
					continue;
				}

				// AN "AT N POINTS" ROW GRANTS NOTHING BELOW ITS THRESHOLD. Issue
				// #1755. How much it grants from there is `PointsPaid`'s answer.
				const int32 Paid = UCataclysmPassiveTree::PointsPaid(*Effect, Spent.Points);
				if (Paid <= 0)
				{
					continue;
				}

				Visit(*Effect, Spent.Node, Paid);
			}
		}
	}
}

bool UCataclysmPassiveTree::IsBuiltAsAnEnchantmentRow(const FCataclysmPassiveEffectRow& Effect)
{
	if (!Effect.Action.IsEmpty())
	{
		return true;
	}

	// BY THE PIPELINE'S OWN READING OF THE NAME, so a spelling the pipeline accepts is classed the way it will be
	// built. A scale this build does not know is left to `AccumulateInto`, which makes it worth nothing.
	ECataclysmStatScale Scale = ECataclysmStatScale::Fixed;
	return !Effect.Scale.IsEmpty()
		&& UCataclysmStatPipeline::ScaleNamed(Effect.Scale, Scale)
		&& (Scale == ECataclysmStatScale::PerOwnStack || Scale == ECataclysmStatScale::PerConsecutiveHit);
}

int32 UCataclysmPassiveTree::PointsPaid(const FCataclysmPassiveEffectRow& Effect, int32 Points)
{
	if (Points <= 0)
	{
		return 0;
	}

	// AT OR PAST ITS UPPER LIMIT: NOTHING. The Saboteur's rows of 2026-11-25 (`MaxPoints`, exclusive): Durable
	// Modifications' 3% a point above 50% Fervour stops at 4 points, where its 6% a point begins.
	if (Effect.MaxPoints > 0 && Points >= Effect.MaxPoints)
	{
		return 0;
	}

	// NO THRESHOLD: EVERY POINT, which is what "per point" means in every description that has one.
	if (Effect.MinPoints <= 0)
	{
		return Points;
	}

	// BELOW THE THRESHOLD: NOTHING. Issue #1755.
	if (Points < Effect.MinPoints)
	{
		return 0;
	}

	// FROM IT: ONCE, OR ONCE FOR EVERY POINT FROM `PerPointFrom` ON. The generator keeps `PerPointFrom` at or below
	// `MinPoints`, so at the threshold this is at least one; the floor at nought is for a hand-edited table.
	return Effect.PerPointFrom > 0 ? FMath::Max(0, Points - Effect.PerPointFrom + 1) : 1;
}

const TCHAR* UCataclysmPassiveTree::PassiveEnchantmentPrefix = TEXT("Passive_");

FString UCataclysmPassiveTree::EnchantmentNameFor(FName Node, int32 Option)
{
	return Option > 0
		? FString::Printf(TEXT("%s%s_Option%d"), PassiveEnchantmentPrefix, *Node.ToString(), Option)
		: FString::Printf(TEXT("%s%s"), PassiveEnchantmentPrefix, *Node.ToString());
}

FString UCataclysmPassiveTree::PlayerNameFor(FName EnchantmentName, const UDataTable* NodeTable)
{
	FString Rest = EnchantmentName.ToString();
	if (!Rest.RemoveFromStart(PassiveEnchantmentPrefix))
	{
		return FString();
	}
	// AN ACTION ROW'S ENDINGS, WHICH `EnchantmentRowsFor` PUTS ON IN THE OTHER ORDER.
	for (const TCHAR* Ending : {TEXT("_Row"), TEXT("_From")})
	{
		FString Before;
		FString After;
		if (Rest.Split(Ending, &Before, &After, ESearchCase::IgnoreCase, ESearchDir::FromEnd) && After.IsNumeric())
		{
			Rest = Before;
		}
	}
	if (const FCataclysmPassiveNodeRow* Whole = FindNode(NodeTable, FName(*Rest)))
	{
		return Whole->NodeName;
	}
	// THE LAST "_Option", so a node whose own name held the word would still be found.
	FString Node;
	FString Option;
	if (Rest.Split(TEXT("_Option"), &Node, &Option, ESearchCase::IgnoreCase, ESearchDir::FromEnd))
	{
		if (const FCataclysmPassiveNodeRow* Capstone = FindNode(NodeTable, FName(*Node)))
		{
			const int32 Number = FCString::Atoi(*Option);
			const FString& Chosen = Number == 1 ? Capstone->Option1Name
				: Number == 2 ? Capstone->Option2Name
				: Capstone->Option3Name;
			return Chosen.IsEmpty() ? Capstone->NodeName : Chosen;
		}
	}
	return FString();
}

TArray<FCataclysmEnchantmentEffectRow> UCataclysmPassiveTree::EnchantmentRowsFor(
	const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable,
	const UDataTable* EffectTable, const TArray<FName>& DamageTypes, TArray<FName>* OutKillChainStackKeys)
{
	TArray<FCataclysmEnchantmentEffectRow> Rows;
	// HOW MANY ACTION ROWS OF ONE NODE, OPTION, ACTION, EVENT AND THRESHOLD HAVE BEEN COPIED, for the name below.
	TMap<FString, int32> ActionRowsSeen;
	ForEachCountedPassiveEffectRow(
		Allocation, NodeTable, EffectTable, DamageTypes,
		[&Rows, &ActionRowsSeen, OutKillChainStackKeys](const FCataclysmPassiveEffectRow& Effect, FName Node,
														 int32 Paid)
		{
			if (!UCataclysmPassiveTree::IsBuiltAsAnEnchantmentRow(Effect))
			{
				return;
			}

			FCataclysmEnchantmentEffectRow& Row = Rows.AddDefaulted_GetRef();
			Row.Enchantment = UCataclysmPassiveTree::EnchantmentNameFor(Node, Effect.Option);
			// AN ACTION ROW GRANTED FROM A POINT THRESHOLD IS KEYED APART, so "1 second for every 4 points" can be one row
			// at 4 points and another at 8 that each act: an action row's trigger, reset and charge keys begin with this
			// name, and two rows sharing one would share one key. The Death trees' slice C6a (2026-11-25): Find the
			// Rhythm, Sidestep and Keep the Count, the last two until the Shadow tree's slice S3 (2026-12-20). Stat
			// rows sum and need no such key; no stat row is renamed.
			if (!Effect.Action.IsEmpty() && Effect.MinPoints > 0)
			{
				Row.Enchantment += FString::Printf(TEXT("_From%d"), Effect.MinPoints);
			}
			// AND A SECOND ACTION ROW OF ONE NODE ON THE SAME ACTION AND EVENT IS KEYED APART TOO, as `_Row2`, so it keeps
			// its own trigger cooldown and count. The Death trees' slice C6b3 (2026-11-25): Opening Found's "1 Fervour
			// per point, or 2 per point if the attacker is Elite or stronger" is 1 always and 1 more for an Elite's
			// attack, both on `dodge`. The generator accepts two such rows only under different conditions or for different
			// skills (In Among Them's basic attack and Heavy skills, 2026-12-21), and they come in the table's order, so the
			// name is the same at every allocation.
			if (!Effect.Action.IsEmpty())
			{
				const int32 Seen = ++ActionRowsSeen.FindOrAdd(Row.Enchantment + TEXT(":") + Effect.Action + TEXT(":")
															   + Effect.ActionEvent);
				if (Seen > 1)
				{
					Row.Enchantment += FString::Printf(TEXT("_Row%d"), Seen);
				}
			}
			Row.Stat = Effect.Stat;
			Row.ValueKind = Effect.ValueKind;

			// THE VALUE AT THESE POINTS, AT BOTH ENDS OF THE RANGE, so the builder's roll (the set rows' 1, for rows
			// handed to it this way) gives it whatever it is.
			Row.ValueLow = Effect.ValuePerPoint * static_cast<float>(Paid);
			Row.ValueHigh = Row.ValueLow;

			Row.RequiredTags = Effect.RequiredTags;
			Row.Condition = Effect.Condition;
			Row.ConditionValue = Effect.ConditionValue;
			Row.Scale = Effect.Scale;
			Row.ScaleStep = Effect.ScaleStep;
			Row.Action = Effect.Action;
			Row.ActionEvent = Effect.ActionEvent;
			Row.FractionOf = Effect.FractionOf;
			Row.ScaleMaxSteps = Effect.ScaleMaxSteps;
			Row.StackSeconds = Effect.StackSeconds;
			Row.ScaleOffset = Effect.ScaleOffset;
			Row.EverySeconds = Effect.EverySeconds;
			Row.EveryNth = Effect.EveryNth;
			Row.Condition2 = Effect.Condition2;
			Row.ConditionValue2 = Effect.ConditionValue2;
			Row.TriggerCooldown = Effect.TriggerCooldown;
			Row.EventValue = Effect.EventValue;
			Row.Ailment = Effect.Ailment;
			Row.DamageShare = Effect.DamageShare;

			// A ROW WITH A CHANCE IS PAID PER POINT IN ITS CHANCE AND NOT IN ITS AMOUNT. The Death trees' slice C6b3
			// (2026-11-25), Tear Loose: "a 2% chance per point to give you 1 Fervour" pays 1 on a chance of 2 for each
			// point. Held at 100, a chance that cannot be exceeded.
			if (Effect.ChancePercent > 0.0f)
			{
				Row.ChancePercent = FMath::Min(100.0f, Effect.ChancePercent * static_cast<float>(Paid));
				Row.ValueLow = Effect.ValuePerPoint;
				Row.ValueHigh = Row.ValueLow;
			}

			// AND THE STACK KEY OF A ROW MARKED AS LENGTHENED BY UNBROKEN CHAIN, as the builder will key its stacks:
			// the Soul Collector tree's slice 5 (2026-12-20), ruled B. Read after the name is final.
			if (OutKillChainStackKeys
				&& Effect.StackSecondsFrom.Equals(UCataclysmFervour::KillChainSecondsStat, ESearchCase::IgnoreCase))
			{
				OutKillChainStackKeys->AddUnique(UCataclysmItemModifiers::OwnStackKeyFor(Row));
			}
		});
	return Rows;
}

FString UCataclysmPassiveTree::LargestRowSourceFor(
	const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable,
	const UDataTable* EffectTable, const TArray<FName>& DamageTypes, const FString& Stat, float& OutValue)
{
	OutValue = 0.0f;
	FName BestNode = NAME_None;
	int32 BestOption = 0;
	ForEachCountedPassiveEffectRow(
		Allocation, NodeTable, EffectTable, DamageTypes,
		[&](const FCataclysmPassiveEffectRow& Effect, FName Node, int32 Paid)
		{
			// THE STAT ROWS `AccumulateInto` READS, AND NO OTHERS.
			if (!Effect.Stat.Equals(Stat, ESearchCase::IgnoreCase)
				|| UCataclysmPassiveTree::IsBuiltAsAnEnchantmentRow(Effect))
			{
				return;
			}
			const float Value = Effect.ValuePerPoint * static_cast<float>(Paid);
			if (BestNode.IsNone() || Value > OutValue)
			{
				OutValue = Value;
				BestNode = Node;
				BestOption = Effect.Option;
			}
		});

	const FCataclysmPassiveNodeRow* Row = BestNode.IsNone() ? nullptr : FindNode(NodeTable, BestNode);
	if (!Row)
	{
		OutValue = 0.0f;
		return FString();
	}
	const FString* OptionName = BestOption == 1 ? &Row->Option1Name
		: BestOption == 2 ? &Row->Option2Name
		: BestOption == 3 ? &Row->Option3Name
		: nullptr;
	return OptionName && !OptionName->IsEmpty() ? *OptionName : Row->NodeName;
}

int32 UCataclysmPassiveTree::AccumulateInto(
	TMap<FName, TArray<FCataclysmStatModifier>>& Totals,
	const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable,
	const UDataTable* EffectTable, const TArray<FName>& DamageTypes)
{
	int32 Added = 0;
	// EVERY ROW BY ITS NODE, FOR TELLING A SENTENCE OF ITS OWN FROM HALF OF A PAIR. Issue #3019; see below.
	const TMap<FName, TArray<const FCataclysmPassiveEffectRow*>> RowsOfEachNode = EffectsByNode(EffectTable);
	ForEachCountedPassiveEffectRow(
		Allocation, NodeTable, EffectTable, DamageTypes,
		[&Totals, &Added, &RowsOfEachNode](const FCataclysmPassiveEffectRow& Row, FName Node, int32 Paid)
		{
			const FCataclysmPassiveEffectRow* Effect = &Row;

			// A ROW THAT ACTS ON AN EVENT, OR COUNTS WHAT AN EVENT GRANTS, IS NOT A MODIFIER MADE HERE. The passive row
			// port of 2026-11-24. `EnchantmentRowsFor` copies it and the enchantment rows' builder makes both its
			// action and, for an own stack, its modifier, so the two carry one key.
			if (UCataclysmPassiveTree::IsBuiltAsAnEnchantmentRow(*Effect))
			{
				return;
			}

			FCataclysmStatModifier Modifier;
			Modifier.Source = ECataclysmModifierSource::PassiveKeystone;
			// THE NAME THE NODE'S ENCHANTMENT-ROW COPIES CARRY, so `PlayerNameFor` reads both kinds of row.
			Modifier.GivenBy = FName(*UCataclysmPassiveTree::EnchantmentNameFor(Node, Effect->Option));

			// AN "AT N POINTS" ROW APPLIES FROM N POINTS, AND ONCE. Issue #1755. So eight points in Scarred Plate
			// grant its 5 crowd control resistance and not 10. UNLESS THE ROW IS PAID PER POINT FROM A POINT ON, the
			// passive row port of 2026-11-24. `PointsPaid` holds all three rules.
			Modifier.Value = Effect->ValuePerPoint * static_cast<float>(Paid);

			if (Effect->ValueKind.Equals(TEXT("more"), ESearchCase::IgnoreCase))
			{
				Modifier.Bucket = ECataclysmStatBucket::More;
			}
			else if (Effect->ValueKind.Equals(TEXT("flat"),
											  ESearchCase::IgnoreCase))
			{
				Modifier.Bucket = ECataclysmStatBucket::Flat;
			}
			// A ROW SAYING THE STAT IS GONE. Issue #1791. The sheets share one
			// vocabulary of kinds, so a node may remove a stat the way an
			// enchantment does, though no node does yet. The value is not read.
			else if (Effect->ValueKind.Equals(TEXT("removed"),
											  ESearchCase::IgnoreCase))
			{
				Modifier.Bucket = ECataclysmStatBucket::Removed;
			}
			else
			{
				Modifier.Bucket = ECataclysmStatBucket::Increased;
			}

			// A ROW STANDS ALONE UNLESS ITS NODE, IN THE SAME OPTION, ALSO WRITES `attack_damage` IN THE SAME KIND. Issue
			// #3019, ruled 2026-12-02: "'increased spell damage' raises the WHOLE spell hit wherever it stands ALONE".
			// A node's "increased damage" is written as an attack row and a spell row (ruled 2026-08-25), and the spell
			// half of that pair keeps raising the flat spell damage alone; a node stating spell damage by itself -- the
			// Ritualist's fifteen -- raises the whole hit of a spell. Read only for a `spell_damage` increase.
			{
				const TArray<const FCataclysmPassiveEffectRow*>* Siblings = RowsOfEachNode.Find(FName(*Effect->Node));
				Modifier.bStandsAlone = !(Siblings && Siblings->ContainsByPredicate(
					[Effect](const FCataclysmPassiveEffectRow* Other)
					{
						return Other && Other != Effect && Other->Option == Effect->Option
							&& Other->Stat.Equals(TEXT("attack_damage"), ESearchCase::IgnoreCase)
							&& Other->ValueKind.Compare(Effect->ValueKind, ESearchCase::IgnoreCase) == 0;
					}));
			}

			for (const FString& Tag : SplitTags(Effect->RequiredTags))
			{
				Modifier.RequiredTags.AddTag(
					FGameplayTag::RequestGameplayTag(FName(*Tag),
													 /*ErrorIfNotFound=*/false));
			}

			// AND THE STATE OF THE CHARACTER IT DEPENDS ON, IF ANY. Issue #959.
			// An empty column is `Always`, which is every row before that issue.
			//
			// READ THROUGH THE ONE SHARED TABLE RATHER THAN A CHAIN KEPT HERE.
			// Issue #1581. This function used to compare the name against eight
			// names of its own while `UCataclysmStatPipeline::ConditionNamed`
			// knew twelve, and nothing compared the two lists: the test that
			// holds the names together reads the generator and the pipeline, and
			// said in its own words that this chain was not read there. So the
			// four names issue #1578 added were known to the generator, known to
			// the pipeline, and unknown here.
			//
			// AN UNRECOGNISED NAME NOW GRANTS NOTHING, WHICH IS THE FIX. It used
			// to leave the modifier at `Always`, so a row this build could not
			// judge became a bonus that held ALL the time -- silently, and in
			// the player's favour. Granting nothing is the direction the scale
			// below already took, and the direction `ConditionHolds` takes for a
			// condition it cannot judge.
			if (!Effect->Condition.IsEmpty())
			{
				if (!UCataclysmStatPipeline::ConditionNamed(Effect->Condition,
															Modifier.Condition))
				{
					UE_LOG(LogCataclysm, Warning,
						   TEXT("Passive node '%s' names the condition '%s', "
								"which this build does not know. The row granted "
								"nothing, rather than granting its bonus with no "
								"condition at all. Regenerate "
								"game/Data/PassiveEffects.csv from the workbook."),
						   *Effect->Node, *Effect->Condition);
					return;
				}

				// AND THE NUMBER IT COMPARES, FOR THE PREDICATES THAT COMPARE
				// ONE. Eight of the seventeen compare nothing -- being Bleeding,
				// the class resource being full, the four that ask what kind of
				// blow this is, and the two of issue #41's slice 2 that ask
				// whether the character is moving -- and a value copied onto one
				// of those is a number the predicate was never meant to have.
				// `ConditionTakesAValue` is the single statement of which are
				// which; this file used to say it by copying the value in six
				// branches and not in two.
				if (UCataclysmStatPipeline::ConditionTakesAValue(
						Modifier.Condition))
				{
					Modifier.ConditionValue = Effect->ConditionValue;
				}
			}

			// AND A SECOND STATE, WHICH MUST HOLD AS WELL. The passive row port of 2026-11-24, by the rule the
			// enchantment rows have kept since issue #1833: both conditions must hold, the literal reading of a
			// sentence naming two. Read as the first is, so an unknown name grants nothing here too.
			if (!Effect->Condition2.IsEmpty())
			{
				if (!UCataclysmStatPipeline::ConditionNamed(Effect->Condition2,
															Modifier.Condition2))
				{
					UE_LOG(LogCataclysm, Warning,
						   TEXT("Passive node '%s' names the second condition '%s', "
								"which this build does not know. The row granted "
								"nothing. Regenerate game/Data/PassiveEffects.csv "
								"from the workbook."),
						   *Effect->Node, *Effect->Condition2);
					return;
				}
				if (UCataclysmStatPipeline::ConditionTakesAValue(
						Modifier.Condition2))
				{
					Modifier.ConditionValue2 = Effect->ConditionValue2;
				}
			}

			// AND THE STATE ITS SIZE GROWS WITH, IF ANY. Issue #968. A different
			// question from the condition above: that decides whether the bonus
			// applies at all, this decides how large it is when it does. A row
			// may carry both.
			//
			// READ THROUGH THE SHARED TABLE TOO, for the reason the condition
			// above is. Issue #1581. This was a second chain, of nine names, and
			// it happened to match `UCataclysmStatPipeline::ScaleNamed` exactly.
			// Nothing held the two together, so the next name added to either
			// one would have parted them the way the condition names had already
			// parted.
			//
			// AN UNRECOGNISED NAME IS MADE WORTH NOTHING RATHER THAN LEFT FIXED,
			// which is what this half always did and is kept deliberately. An
			// unknown scale left as `Fixed` would grant its FULL value at every
			// state -- for Vicious Onslaught that is the bonus for a character at
			// death's door, handed to one at full health. A step of nothing makes
			// `ScaledValue` answer zero.
			//
			// SO THE TWO HALVES GRANT NOTHING IN TWO DIFFERENT WAYS, and that is
			// deliberate rather than an oversight. An unknown condition drops the
			// row; an unknown scale keeps it and makes it worth zero. Both are
			// worth nothing to the character. They differ only in the count
			// `AccumulateInto` returns, and a caller reads that count to tell
			// "nothing applied" from "nothing was spent".
			if (!Effect->Scale.IsEmpty())
			{
				if (UCataclysmStatPipeline::ScaleNamed(Effect->Scale,
													   Modifier.Scale))
				{
					Modifier.ScaleStep = Effect->ScaleStep;

					// AND ITS CAP, IF THE ROW STATES ONE. The demonic tree
					// rework of 2026-11-24: Wall of Servants' "up to 20%
					// less" is 20 steps. Only on a scale this build knows, so
					// a cap never lands on a modifier left at nothing below;
					// never below nought, which means no cap.
					Modifier.ScaleMaxSteps = FMath::Max(0, Effect->ScaleMaxSteps);

					// AND HOW MUCH OF THE READING IS NOT COUNTED, IF THE ROW STATES ANY. The passive row port of
					// 2026-11-24, as the enchantment rows have had since issue #1686: "for every 1,000 maximum health
					// above 10,000" is 10,000. Only on a scale this build knows, as the cap is.
					Modifier.ScaleOffset = Effect->ScaleOffset;
				}
				else
				{
					Modifier.Scale =
						ECataclysmStatScale::PerPercentOfMaximumHealthMissing;
					Modifier.ScaleStep = 0.0f;

					UE_LOG(LogCataclysm, Warning,
						   TEXT("Passive node '%s' names the scale '%s', which "
								"this build does not know. The bonus was made "
								"worth nothing rather than worth its full value. "
								"Regenerate game/Data/PassiveEffects.csv from the "
								"workbook."),
						   *Effect->Node, *Effect->Scale);
				}
			}

			// AND HOW FAR "NEAR" IS, FOR THE TWO READINGS THAT COUNT NEARBY
			// ENEMIES. Issue #1597. Copied unconditionally rather than inside
			// the two branches above, because the condition and the scale can
			// both want it and a row may carry one of each.
			//
			// A ROW THAT COUNTS NOTHING CARRIES -1 AND IS LEFT AT -1, which is
			// what `FCataclysmStatModifier` already defaults to, so this line
			// changes nothing for the rows that do not count enemies.
			//
			// AND A THIRD READER SINCE THE DEATH TREES' SLICE C4c2 (2026-11-25):
			// Grim Wake's rows under `target_near_your_kill_within_seconds`
			// carry the radius around a kill's body that
			// `UCataclysmFervour::MarkNearAKill` marks within.
			Modifier.ReachMetres = Effect->ReachMetres;

			Totals.FindOrAdd(FName(*Effect->Stat)).Add(Modifier);
			++Added;
		});

	return Added;
}

TMap<FName, TArray<FCataclysmStatModifier>> UCataclysmPassiveTree::ModifiersFor(
	const FCataclysmPassiveAllocation& Allocation, const UDataTable* NodeTable,
	const UDataTable* EffectTable, const TArray<FName>& DamageTypes)
{
	TMap<FName, TArray<FCataclysmStatModifier>> Out;
	AccumulateInto(Out, Allocation, NodeTable, EffectTable, DamageTypes);
	return Out;
}

// ---------------------------------------------------------------------------
// More points spent than earned. Ruled 2026-10-09.
// ---------------------------------------------------------------------------

FCataclysmPassiveAllocation UCataclysmPassiveTree::ReducedToPointsEarned(
	const FCataclysmPassiveAllocation& Allocation, int32 PointsEarned)
{
	FCataclysmPassiveAllocation Reduced = Allocation;

	int32 Excess = PointsAddingNothing(Allocation, PointsEarned);

	// FROM THE END OF THE ARRAY TOWARDS ITS START, which is from the last node
	// first touched towards the first (P1). Walking backwards also makes
	// removing the entry at `Index` safe: every entry still to be visited sits
	// before it.
	for (int32 Index = Reduced.Nodes.Num() - 1; Index >= 0 && Excess > 0; --Index)
	{
		FCataclysmSpentNode& Spent = Reduced.Nodes[Index];
		if (Spent.Points <= 0)
		{
			// AN ENTRY HOLDING A CAPSTONE'S CHOICE AND NO POINT has nothing to
			// give up. It grants nothing either way, so it is left as it is.
			continue;
		}

		const int32 Taken = FMath::Min(Spent.Points, Excess);
		Spent.Points -= Taken;
		Excess -= Taken;

		if (Spent.Points == 0)
		{
			// THE WHOLE ENTRY, its chosen option included (P4). This is the
			// copy; the character's own allocation keeps both.
			Reduced.Nodes.RemoveAt(Index);
		}
	}

	return Reduced;
}

int32 UCataclysmPassiveTree::PointsAddingNothing(
	const FCataclysmPassiveAllocation& Allocation, int32 PointsEarned)
{
	// A NEGATIVE FIGURE FOR POINTS EARNED IS READ AS NOUGHT, so the answer is
	// never more than the allocation holds.
	return FMath::Max(0, Allocation.Total() - FMath::Max(0, PointsEarned));
}

int32 UCataclysmPassiveTree::PointsAddingNothingIn(
	const FCataclysmPassiveAllocation& Allocation, int32 PointsEarned, FName Node)
{
	return Allocation.PointsIn(Node)
		- ReducedToPointsEarned(Allocation, PointsEarned).PointsIn(Node);
}

FString UCataclysmPassiveTree::DescribePoints(
	const FCataclysmPassiveAllocation& Allocation, int32 PointsEarned)
{
	// THE BUDGET IS PART OF THE LINE. 230 is what every class tree is designed
	// against and what a player is planning towards, and a bare "38 earned"
	// says nothing about how far through that is.
	FString Line = FString::Printf(
		TEXT("Passive points    %d unspent of %d earned    the budget is %d"),
		FMath::Max(0, PointsEarned - Allocation.Total()), PointsEarned,
		UCataclysmPassivePoints::Budget);

	const int32 Idle = PointsAddingNothing(Allocation, PointsEarned);
	if (Idle > 0)
	{
		Line += FString::Printf(
			TEXT("    %d spent point%s nothing: gear that granted points is no "
				 "longer worn"),
			Idle, Idle == 1 ? TEXT(" adds") : TEXT("s add"));
	}
	return Line;
}
