// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmEmpireTreeWidget.h"
#include "Cataclysm.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/Image.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Data/CataclysmDataRows.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmChoiceButton.h"
// The dungeons whose timers run out within a respec's days, issue #2857.
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireTreeLayout.h"
#include "Interface/CataclysmPassiveTreeLayout.h"
#include "Character/CataclysmPassiveTree.h"
#include "Interface/CataclysmPassiveTreeWidget.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"

const UDataTable* UCataclysmEmpireTreeWidget::NodeTable() const
{
	if (!Nodes)
	{
		// MUTABLE THROUGH A CONST FUNCTION, for the class tree screen's reason: loading the table is caching.
		const_cast<UCataclysmEmpireTreeWidget*>(this)->Nodes = UCataclysmEmpireTree::LoadNodeTable();
	}
	return Nodes;
}

const UDataTable* UCataclysmEmpireTreeWidget::EdgeTable() const
{
	if (!Edges)
	{
		const_cast<UCataclysmEmpireTreeWidget*>(this)->Edges = UCataclysmEmpireTree::LoadEdgeTable();
	}
	return Edges;
}

const UDataTable* UCataclysmEmpireTreeWidget::DecorationTable() const
{
	if (!Decorations)
	{
		const_cast<UCataclysmEmpireTreeWidget*>(this)->Decorations = UCataclysmEmpireTree::LoadDecorationTable();
	}
	return Decorations;
}

void UCataclysmEmpireTreeWidget::SetTables(const UDataTable* InNodeTable, const UDataTable* InEdgeTable,
										   const UDataTable* InDecorationTable)
{
	Nodes = InNodeTable;
	Edges = InEdgeTable;
	Decorations = InDecorationTable;
	// THE DRAWING IS MADE AGAIN FROM THE NEW TABLES on the next refresh.
	bGraphBuilt = false;
}

int32 UCataclysmEmpireTreeWidget::SpentInView(const FString& View) const
{
	const FCataclysmPassiveAllocation& Spent = Allocation();
	return View == UCataclysmEmpireTreeLayout::WholeTreeView ? UCataclysmEmpireTree::SpentInTree(Spent)
															: UCataclysmEmpireTree::SpentInBranch(NodeTable(), Spent, View);
}

void UCataclysmEmpireTreeWidget::SetWorldContextForTests(UObject* InContext)
{
	ContextForTests = InContext;
}

void UCataclysmEmpireTreeWidget::SetPanelSizeForTests(FVector2D Size)
{
	PanelSizeForTests = Size;
}

const UObject* UCataclysmEmpireTreeWidget::Context() const
{
	// THE TEST'S WORLD WHEN ONE WAS GIVEN, and this widget otherwise, whose world is the owning player's.
	return ContextForTests != nullptr ? ContextForTests.Get() : static_cast<const UObject*>(this);
}

bool UCataclysmEmpireTreeWidget::Held(FCataclysmHeldEmpireTree& OutHeld) const
{
	return UCataclysmGameInstance::EmpireTreeHeldBy(Context(), OutHeld);
}

const FCataclysmPassiveAllocation& UCataclysmEmpireTreeWidget::Allocation() const
{
	static const FCataclysmPassiveAllocation Nothing;
	FCataclysmHeldEmpireTree Tree;
	return Held(Tree) ? *Tree.Allocation : Nothing;
}

bool UCataclysmEmpireTreeWidget::HasAFreeRespec() const
{
	FCataclysmHeldEmpireTree Tree;
	return Held(Tree) && Tree.HasAFreeRespec();
}

int32 UCataclysmEmpireTreeWidget::RespecDaysNow() const
{
	// THE FREE ONE COSTS NO DAYS and is used first (2026-12-30).
	if (HasAFreeRespec())
	{
		return 0;
	}
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Context(), /*bStartIfNone*/ false);
	return Run != nullptr ? UCataclysmEmpireTree::RespecDays(Run->Surges != nullptr ? Run->Surges->LethalityRung : 0)
						  : 0;
}

bool UCataclysmEmpireTreeWidget::ShowBranch(const FString& Branch)
{
	if (!UCataclysmEmpireTreeLayout::Views().Contains(Branch))
	{
		return false;
	}

	ShownBranch = Branch;
	LastRefusal.Reset();
	LastTouched = NAME_None;
	ChoosingOptionFor = NAME_None;
	bChoosingExtraOption = false;
	ConfirmingPurchaseOf = NAME_None;
	bAwaitingTheSecondRespecPress = false;

	// THE SAME DRAWING, FITTED TO THE VIEW: every view draws the whole tree, so nothing is rebuilt.
	FitToBranch();
	RefreshDisplay();
	return true;
}

TArray<FName> UCataclysmEmpireTreeWidget::ShownNodes() const
{
	TArray<FName> Out;
	for (const FString& Branch : UCataclysmEmpireTree::BranchNames())
	{
		Out.Append(UCataclysmEmpireTree::NodesIn(NodeTable(), Branch));
	}
	return Out;
}

bool UCataclysmEmpireTreeWidget::BuyPoint(FName Node)
{
	LastTouched = Node;
	bAwaitingTheSecondRespecPress = false;
	const bool bBought = UCataclysmGameInstance::BuyEmpireTreePoint(Context(), Node, LastRefusal);
	RefreshDisplay();
	return bBought;
}

bool UCataclysmEmpireTreeWidget::ChooseOption(FName Node, int32 Option)
{
	LastTouched = Node;
	bAwaitingTheSecondRespecPress = false;
	const bool bChosen = UCataclysmGameInstance::ChooseEmpireTreeOption(Context(), Node, Option, LastRefusal);
	RefreshDisplay();
	return bChosen;
}

bool UCataclysmEmpireTreeWidget::ChooseExtraOption(FName Node, int32 Option)
{
	LastTouched = Node;
	bAwaitingTheSecondRespecPress = false;
	const bool bTaken = UCataclysmGameInstance::ChooseEmpireTreeExtraOption(Context(), Node, Option, LastRefusal);
	RefreshDisplay();
	return bTaken;
}

bool UCataclysmEmpireTreeWidget::TouchNode(FName Node)
{
	bAwaitingTheSecondRespecPress = false;
	// ANY OTHER PRESS CANCELS A PURCHASE BEING ASKED ABOUT, as it cancels the respec's second press. A click on the same
	// capstone asks again below.
	ConfirmingPurchaseOf = NAME_None;

	// AND A KEYSTONE THAT OFFERS A CHOICE, ONCE IT IS BOUGHT: Auto-Loot, whose click shows its two options whether one is
	// chosen or not, so the choice can be changed (2026-12-30). The owner, who had bought it: "Auto loot doesn't let you
	// pick between dismantle or gold?"
	const bool bKeystoneChoice = UCataclysmEmpireTree::OffersAKeystoneChoice(NodeTable(), Allocation(), Node);
	if (bKeystoneChoice || UCataclysmEmpireTree::AwaitsAnOptionChoice(NodeTable(), Allocation(), Node))
	{
		// DURING A WALK THE OPTIONS ARE NOT OFFERED: choosing one would be refused, so the click says why now, as a click
		// on any other node does through `BuyPoint`. The coordinating session's S2 of 2026-11-18.
		const FString WalkRefusal = UCataclysmGameInstance::EmpireTreeChangeRefusal(Context());
		if (!WalkRefusal.IsEmpty())
		{
			LastTouched = Node;
			ChoosingOptionFor = NAME_None;
			bChoosingExtraOption = false;
			LastRefusal = WalkRefusal;
			RefreshDisplay();
			return false;
		}

		// THE OPTIONS, NOT A POINT: a centre capstone takes no point until one is chosen, the class trees' issue #1064.
		LastTouched = Node;
		ChoosingOptionFor = Node;
		bChoosingExtraOption = false;
		const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
		const FString Name = Row != nullptr ? Row->NodeName : Node.ToString();
		LastRefusal = bKeystoneChoice
			? FString::Printf(TEXT("Choose what %s does, in the list. You can change it between dungeons."), *Name)
			: FString::Printf(TEXT("%s has opened. Take one of its three options, in the list. The choice stands "
								   "until a respec."),
							  *Name);
		RefreshDisplay();
		return true;
	}

	// AN EARLIER MILESTONE WHILE IMPERIAL PROWESS'S EXTRA OPTION IS OPEN THERE: its options, offered as that extra one
	// (issue #2741 slice 8), and refused during a walk as a choice is.
	if (UCataclysmEmpireTree::OffersAnExtraOption(NodeTable(), UCataclysmEmpireTree::LoadEffectTable(), Allocation(),
												  Node))
	{
		LastTouched = Node;
		const FString WalkRefusal = UCataclysmGameInstance::EmpireTreeChangeRefusal(Context());
		if (!WalkRefusal.IsEmpty())
		{
			ChoosingOptionFor = NAME_None;
			bChoosingExtraOption = false;
			LastRefusal = WalkRefusal;
			RefreshDisplay();
			return false;
		}
		ChoosingOptionFor = Node;
		bChoosingExtraOption = true;
		const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
		LastRefusal = FString::Printf(TEXT("%s lets %s take a second option. Take one in the list. It stands until a "
										   "respec."),
									  *UCataclysmEmpireTree::ExtraOptionGranterName(
										  NodeTable(), UCataclysmEmpireTree::LoadEffectTable()),
									  Row != nullptr ? *Row->NodeName : *Node.ToString());
		RefreshDisplay();
		return true;
	}

	// A CENTRE CAPSTONE WITH ITS OPTION CHOSEN ASKS BEFORE ITS POINT IS BOUGHT, naming the option. The owner, 2026-12-02:
	// "yes, show the chosen option and confirm". They bought Foundations of the Empire's point thinking the choice had
	// been skipped; The Aegis of Hope had been chosen two days before, and the click bought with no word of it. A
	// purchase the rules refuse is not asked about (`AsksBeforeBuying`): `BuyPoint` below says why at once.
	ChoosingOptionFor = NAME_None;
	bChoosingExtraOption = false;
	if (AsksBeforeBuying(Node))
	{
		const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
		const TArray<FString> Names = UCataclysmEmpireTree::OptionNamesOf(*Row);
		const int32 Chosen = Allocation().ChosenOptionIn(Node);
		LastTouched = Node;
		ConfirmingPurchaseOf = Node;
		LastRefusal = UCataclysmPassiveTreeLayout::CapstonePurchaseQuestion(
			Row->NodeName, Names.IsValidIndex(Chosen - 1) ? Names[Chosen - 1] : FString());
		RefreshDisplay();
		return true;
	}

	// ANY OTHER NODE PUTS THE VIEWS BACK. Safe to rebuild the list from here: this click came from a button on the graph,
	// not from one of the list's own children. The way out of the options without deciding is the list's Back entry
	// since 2026-12-02; until then it was this, and it bought a point.
	const bool bBought = BuyPoint(Node);
	// A KEYSTONE THAT OFFERS A CHOICE ASKS FOR IT AS SOON AS IT IS BOUGHT: it does nothing until one is chosen.
	if (bBought && UCataclysmEmpireTree::OffersAKeystoneChoice(NodeTable(), Allocation(), Node))
	{
		TouchNode(Node);
	}
	return bBought;
}

bool UCataclysmEmpireTreeWidget::AsksBeforeBuying(FName Node) const
{
	if (!UCataclysmEmpireTree::IsCentreCapstone(NodeTable(), Node))
	{
		return false;
	}
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
	const FCataclysmPassiveAllocation& Spent = Allocation();
	return Row && Spent.ChosenOptionIn(Node) > 0 && Spent.PointsIn(Node) < Row->MaxPoints
		&& UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Context(), Node).IsEmpty();
}

bool UCataclysmEmpireTreeWidget::PressListEntry(FName Value)
{
	bAwaitingTheSecondRespecPress = false;

	// CONFIRM BUYS THE POINT ASKED ABOUT, through the game instance, as any other purchase is.
	if (Value == UCataclysmPassiveTreeLayout::ConfirmEntry())
	{
		const FName Node = ConfirmingPurchaseOf;
		ConfirmingPurchaseOf = NAME_None;
		if (Node.IsNone())
		{
			RefreshDisplay();
			return false;
		}
		return BuyPoint(Node);
	}

	// CANCEL AND BACK SPEND NOTHING AND CHOOSE NOTHING: the views come back. On this screen Cancel is the way back from
	// the question, so the question's list has no Back beside it; Back is the way out of a capstone's options.
	if (Value == UCataclysmPassiveTreeLayout::CancelEntry() || Value == UCataclysmPassiveTreeLayout::BackEntry())
	{
		const bool bWasOffered = Value == UCataclysmPassiveTreeLayout::CancelEntry() ? !ConfirmingPurchaseOf.IsNone()
																					 : !ChoosingOptionFor.IsNone();
		ConfirmingPurchaseOf = NAME_None;
		ChoosingOptionFor = NAME_None;
		bChoosingExtraOption = false;
		LastRefusal.Reset();
		RefreshDisplay();
		return bWasOffered;
	}

	const int32 Option = OptionFromValue(Value);
	if (Option > 0)
	{
		if (ChoosingOptionFor.IsNone())
		{
			return false;
		}
		const FName Capstone = ChoosingOptionFor;

		// IMPERIAL PROWESS'S EXTRA OPTION GOES THROUGH ITS OWN CALL (issue #2741 slice 8), and asks nothing: it takes no
		// point of its own, since the capstone's own point is bought before it can be taken. The list stays: its three
		// values do not change, so it is relabelled in place, not emptied under the click.
		if (bChoosingExtraOption)
		{
			ChooseExtraOption(Capstone, Option);
			return Allocation().ExtraOptionIn(Capstone) == Option;
		}

		// A REFUSED CHOICE KEEPS THE OPTIONS ON SCREEN, with the reason under the branch.
		ChooseOption(Capstone, Option);
		if (Allocation().ChosenOptionIn(Capstone) != Option)
		{
			return false;
		}
		// A KEYSTONE'S POINT IS ALREADY BOUGHT, so its choice acts at once and nothing is asked. The options stay on screen,
		// the one chosen marked, with Back beside them.
		if (UCataclysmEmpireTree::OffersAKeystoneChoice(NodeTable(), Allocation(), Capstone))
		{
			const FCataclysmEmpireTreeNodeRow* Keystone = UCataclysmEmpireTree::FindNode(NodeTable(), Capstone);
			LastRefusal = FString::Printf(TEXT("%s is chosen. You can change it between dungeons."),
										  *UCataclysmEmpireTree::OptionNamesOf(*Keystone)[Option - 1]);
			RefreshDisplay();
			return true;
		}

		// CHOSEN, OR CHOSEN AGAIN: THE PURCHASE IS ASKED AT ONCE. The owner, 2026-12-03: "I'm still not able to actually
		// select a capstone option in the empire tree". Pressing an option only chose it; buying took a second click, on
		// the capstone's mark, and nothing on screen said so. They chose "Choose, then ask at once": "Pressing an option
		// shows \"Buy Foundations of the Empire with The Aegis of Hope?\" straight away, with Confirm and Cancel. With no
		// point to spend, it says the option is chosen and becomes active when you spend a point." Pressing the option
		// already chosen asks too: that is what they pressed seventeen times.
		const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Capstone);
		const TArray<FString> Names = Row != nullptr ? UCataclysmEmpireTree::OptionNamesOf(*Row) : TArray<FString>();
		const FString OptionName = Names.IsValidIndex(Option - 1) ? Names[Option - 1] : FString::FromInt(Option);
		const FString CapstoneName = Row != nullptr ? Row->NodeName : Capstone.ToString();
		if (AsksBeforeBuying(Capstone))
		{
			// THE LIST BECOMES CONFIRM AND CANCEL. `FillList` leaves the rebuild to the next frame while one of the list's
			// own buttons is being pressed, so the option pressed is not torn down under its own click.
			ChoosingOptionFor = NAME_None;
			LastTouched = Capstone;
			ConfirmingPurchaseOf = Capstone;
			LastRefusal = UCataclysmPassiveTreeLayout::CapstonePurchaseQuestion(CapstoneName, OptionName);
			RefreshDisplay();
			return true;
		}

		// THE POINT CANNOT BE BOUGHT NOW: the option is chosen, and the line says why it waits, in the words the purchase
		// would be refused with. The options stay, so a press once a point is earned asks.
		if (Row != nullptr && Allocation().PointsIn(Capstone) < Row->MaxPoints)
		{
			LastRefusal = FString::Printf(TEXT("%s is chosen. It becomes active when %s's point is bought. %s"),
										  *OptionName, *CapstoneName,
										  *UCataclysmGameInstance::RefusalForBuyingEmpireTreePoint(Context(), Capstone));
			RefreshDisplay();
		}
		return true;
	}
	return ShowBranch(Value.ToString());
}

bool UCataclysmEmpireTreeWidget::PressRespec()
{
	// A PURCHASE BEING ASKED ABOUT IS CANCELLED by this press, as by any other.
	ConfirmingPurchaseOf = NAME_None;
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(Context(), /*bStartIfNone*/ false);
	const int32 Today = Run != nullptr ? Run->Day() : INDEX_NONE;
	if (!bAwaitingTheSecondRespecPress || Today != RespecAskedOnDay)
	{
		RespecAskedOnDay = Today;
		// A RESPEC THE RULES WOULD REFUSE SAYS SO NOW, and asks for no second press: during a walk, with nothing spent or
		// chosen, with no run to take the days from, or with no tree.
		FCataclysmHeldEmpireTree Tree;
		FString Refusal;
		if (!Held(Tree))
		{
			Refusal = Tree.Why;
		}
		else
		{
			Refusal = UCataclysmGameInstance::EmpireTreeChangeRefusal(Context());
			if (Refusal.IsEmpty())
			{
				// A FREE RESPEC NEEDS NO RUN: it takes no days from one.
				Refusal = UCataclysmEmpireTree::RefusalForRespec(
					*Tree.Allocation,
					Tree.HasAFreeRespec()
						|| UCataclysmGameInstance::EmpireRunFor(Context(), /*bStartIfNone*/ false) != nullptr);
			}
		}

		// A RESPEC THE RULES ALLOW SAYS WHICH DUNGEONS' TIMERS RUN OUT WITHIN ITS DAYS, as a forge craft's first press does,
		// in the line the screen says a refusal in; nothing when none does. Issue #2857. ITS DAYS PASS UNDER AN EMPTY TREE,
		// whose dungeons can have fewer floors and less time than they show now, since 2026-12-31.
		LastRefusal = Refusal.IsEmpty()
			? UCataclysmEmpireMapLayout::TimersRunningOutTextUnder(
				  UCataclysmGameInstance::EmpireRunFor(Context(), /*bStartIfNone*/ false), RespecDaysNow(),
				  FCataclysmEmpireTreeBonuses()).TrimStart()
			: Refusal;
		bAwaitingTheSecondRespecPress = Refusal.IsEmpty();
		RefreshDisplay();
		return false;
	}

	bAwaitingTheSecondRespecPress = false;
	ChoosingOptionFor = NAME_None;
	bChoosingExtraOption = false;
	int32 Returned = 0;
	int32 Days = 0;
	const bool bRespecced = UCataclysmGameInstance::RespecEmpireTree(Context(), Returned, Days, LastRefusal);
	// AND WHAT ITS DAYS DID, in the same line, when they did anything it names. Issue #2857. A free respec passed no
	// day, so it says nothing: what the last days in the capital did is not its account.
	if (bRespecced && Days > 0)
	{
		LastRefusal = UCataclysmGameInstance::CapitalDaysAccountIn(Context());
	}
	RefreshDisplay();
	return bRespecced;
}

FText UCataclysmEmpireTreeWidget::BankText() const
{
	FCataclysmHeldEmpireTree Tree;
	if (!Held(Tree))
	{
		return FText::FromString(Tree.Why);
	}
	return FText::FromString(UCataclysmEmpireTreeLayout::BankLine(*Tree.Bank, Tree.bTheCharactersOwn));
}

FText UCataclysmEmpireTreeWidget::BranchText() const
{
	if (ShownBranch.IsEmpty())
	{
		return FText::GetEmpty();
	}
	const int32 Open = UCataclysmGameInstance::OpenTierFor(Context());
	return FText::FromString(UCataclysmEmpireTreeLayout::BranchLine(
		ShownBranch, SpentInView(ShownBranch), UCataclysmEmpireTree::SpentAwake(NodeTable(), Allocation(), Open, ShownBranch),
		SpentInView(UCataclysmEmpireTreeLayout::WholeTreeView),
		UCataclysmEmpireTree::SpentAwake(NodeTable(), Allocation(), Open)));
}

FText UCataclysmEmpireTreeWidget::RefusalText() const
{
	// DURING A WALK THE SCREEN SAYS SO WHEN NOTHING ELSE WAS REFUSED, the coordinating session's S2 of 2026-11-18.
	return FText::FromString(LastRefusal.IsEmpty() ? UCataclysmGameInstance::EmpireTreeChangeRefusal(Context())
												   : LastRefusal);
}

FText UCataclysmEmpireTreeWidget::RespecText() const
{
	// "Respec: free" WHILE THE FREE ONE IS UNUSED (2026-12-30), and the days of the run after it.
	return FText::FromString(HasAFreeRespec()
		? UCataclysmEmpireTreeLayout::FreeRespecLabel(bAwaitingTheSecondRespecPress)
		: UCataclysmEmpireTreeLayout::RespecLabel(RespecDaysNow(), bAwaitingTheSecondRespecPress));
}

FText UCataclysmEmpireTreeWidget::DescriptionText() const
{
	const FName Node = ChoosingOptionFor.IsNone() ? LastTouched : ChoosingOptionFor;
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
	if (Row == nullptr)
	{
		return FText::GetEmpty();
	}

	FCataclysmHeldEmpireTree Tree;
	const bool bHeld = Held(Tree);
	const FCataclysmPassiveAllocation& Spent = Allocation();
	const FString Refusal = bHeld ? UCataclysmEmpireTree::RefusalForSpending(NodeTable(), EdgeTable(), Spent, Node,
																			 *Tree.Bank)
								  : FString();
	// A NODE WHOSE CIRCLE THE RUN'S TIER HAS NOT OPENED SAYS SO, whether or not it holds points, so it is read before a
	// point goes in: "Works from tier 3. This run is in tier 1." Without a run, as tier 1. The owner's yes of 2026-12-30.
	const FString Sleeping =
		UCataclysmEmpireTree::SleepingLine(NodeTable(), Node, UCataclysmGameInstance::OpenTierFor(Context()));
	return FText::FromString(UCataclysmEmpireTreeLayout::NodeDetail(
		*Row, Spent.PointsIn(Node), Spent.ChosenOptionIn(Node), Refusal, Spent.ExtraOptionIn(Node),
		UCataclysmEmpireTree::ExtraOptionGranterName(NodeTable(), UCataclysmEmpireTree::LoadEffectTable()))
		+ (Sleeping.IsEmpty() ? FString() : TEXT(" ") + Sleeping)
		+ UCataclysmEmpireTreeLayout::CowLevelNote(UCataclysmEmpireTree::LoadEffectTable(), Node));
}

void UCataclysmEmpireTreeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	// AS THE CLASS TREE'S SCREEN DOES, with the refusal where it is always seen. Issue #1080.
	UCataclysmPassiveTreeWidget::PutTextBesideTheTree(GraphCanvas, RefusalLabel, DescriptionLabel);
}

void UCataclysmEmpireTreeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (TitleLabel)
	{
		TitleLabel->SetText(Title);
	}

	// OPAQUE, IN THE PREVIEW'S NEAR-BLACK: the shared panel colour lets the empire map show through at 6%, and its city
	// boxes read through the rings (the packaged game, 2026-11-27).
	if (Backdrop)
	{
		Backdrop->SetBrushColor(UCataclysmEmpireTreeLayout::BackdropColour());
	}

	// WHITE WORDS NEED A DARK BUTTON: the Widget Blueprint's two are the engine's light gray.
	UCataclysmChoiceButton::GivePlainFace(RespecButton);
	UCataclysmChoiceButton::GivePlainFace(CloseButton);
	if (RespecButton)
	{
		RespecButton->OnClicked.AddUniqueDynamic(this, &UCataclysmEmpireTreeWidget::HandleRespecClicked);
	}
	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCataclysmEmpireTreeWidget::HandleCloseClicked);
	}

	// A RESPEC BEING ASKED ABOUT WHEN THE SCREEN WAS CLOSED IS NOT STILL ASKED when it opens, as on the class tree screen and
	// the character sheet.
	if (bAwaitingTheSecondRespecPress)
	{
		bAwaitingTheSecondRespecPress = false;
		LastRefusal.Reset();
	}

	// THE FIRST VIEW, the whole tree, when none was chosen: the tree as the owner built it.
	if (ShownBranch.IsEmpty())
	{
		const TArray<FString> Views = UCataclysmEmpireTreeLayout::Views();
		if (Views.Num() > 0)
		{
			ShownBranch = Views[0];
		}
	}

	RefreshDisplay();
	FitToBranch();
}

void UCataclysmEmpireTreeWidget::RefreshDisplay()
{
	FillList();

	// THE DRAWING IS MADE ONCE, for the class tree screen's reason: a refresh happens on every click, and rebuilding then
	// would destroy the button whose click is still being dispatched. Every view draws the same tree.
	if (!bGraphBuilt)
	{
		BuildGraph();
		FitToBranch();
	}
	PlaceGraph();

	if (BankLabel)
	{
		BankLabel->SetText(BankText());
	}
	if (BranchLabel)
	{
		BranchLabel->SetText(BranchText());
	}
	if (RefusalLabel)
	{
		RefusalLabel->SetText(RefusalText());
		UCataclysmPassiveTreeWidget::ShowFromTheTopWhenItIsAnother(RefusalLabel, RefusalText().ToString(),
																   LastRefusalShown);
	}
	ShowDescription();
	if (RespecLabel)
	{
		RespecLabel->SetText(RespecText());
	}
}

UClass* UCataclysmEmpireTreeWidget::LoadedChoiceButtonClass()
{
	if (ResolvedChoiceButtonClass)
	{
		return ResolvedChoiceButtonClass;
	}

	ResolvedChoiceButtonClass = ChoiceButtonClass.LoadSynchronous();
	if (!ResolvedChoiceButtonClass && !bComplainedAboutTheChoiceButtonClass)
	{
		bComplainedAboutTheChoiceButtonClass = true;
		UE_LOG(LogCataclysm, Error,
			   TEXT("The empire upgrade tree screen draws nothing, because %s could not be loaded. Run  python "
					"tools/run_editor_python.py tools/generate_interface_assets.py  to build it."),
			   *ChoiceButtonClass.ToString());
	}
	return ResolvedChoiceButtonClass;
}

void UCataclysmEmpireTreeWidget::FillList()
{
	if (!BranchBox)
	{
		return;
	}
	UClass* ButtonClass = LoadedChoiceButtonClass();
	if (!ButtonClass)
	{
		return;
	}

	const TArray<FName> Values = ListValues();

	// REBUILT ONLY WHEN THE VALUES CHANGED, the class tree screen's rule: emptying the list from inside one of its own
	// children's click would tear down the button whose event is still being dispatched.
	bool bNeedsBuilding = BranchBox->GetChildrenCount() != Values.Num();
	for (int32 Index = 0; !bNeedsBuilding && Index < Values.Num(); ++Index)
	{
		const UCataclysmChoiceButton* Existing = Cast<UCataclysmChoiceButton>(BranchBox->GetChildAt(Index));
		bNeedsBuilding = !Existing || Existing->GetChoiceValue() != Values[Index];
	}
	// AND SO A PRESS OF ONE OF THEM THAT CHANGES THE VALUES -- Back, Confirm, Cancel -- LEAVES THE REBUILD TO THE NEXT
	// FRAME (`NativeTick`), when no click of the list's is being dispatched.
	if (bNeedsBuilding && bPressingTheList)
	{
		bListRebuildPending = true;
		return;
	}
	if (bNeedsBuilding)
	{
		BranchBox->ClearChildren();
		for (const FName& Value : Values)
		{
			if (UCataclysmChoiceButton* Button = CreateWidget<UCataclysmChoiceButton>(this, ButtonClass))
			{
				Button->SetPlainFace();
				Button->SetChoice(Value, FText::FromName(Value), false, true);
				Button->OnChoiceClicked.AddDynamic(this, &UCataclysmEmpireTreeWidget::HandleBranchClicked);
				BranchBox->AddChild(Button);
			}
		}
	}

	const FCataclysmEmpireTreeNodeRow* Capstone = UCataclysmEmpireTree::FindNode(NodeTable(), ChoosingOptionFor);
	const TArray<FString> Names = Capstone != nullptr ? UCataclysmEmpireTree::OptionNamesOf(*Capstone) : TArray<FString>();
	const int32 Chosen = Allocation().ChosenOptionIn(ChoosingOptionFor);
	const int32 Extra = Allocation().ExtraOptionIn(ChoosingOptionFor);
	const FString Granter = Extra > 0
		? UCataclysmEmpireTree::ExtraOptionGranterName(NodeTable(), UCataclysmEmpireTree::LoadEffectTable())
		: FString();
	for (int32 Index = 0; Index < BranchBox->GetChildrenCount(); ++Index)
	{
		UCataclysmChoiceButton* Button = Cast<UCataclysmChoiceButton>(BranchBox->GetChildAt(Index));
		if (!Button)
		{
			continue;
		}
		const FName Value = Button->GetChoiceValue();
		// CONFIRM, CANCEL AND BACK SAY WHAT THEY DO; the question they answer is the line under the branch.
		const FString Entry = UCataclysmPassiveTreeLayout::EntryLabel(Value);
		if (!Entry.IsEmpty())
		{
			Button->SetChoice(Value, FText::FromString(Entry), false, true);
			Button->SetDimmed(false);
			continue;
		}
		const int32 Option = OptionFromValue(Value);
		if (Option > 0)
		{
			const FString Name = Names.IsValidIndex(Option - 1) ? Names[Option - 1] : FString();
			const FString WaitsOn = UCataclysmEmpireTree::OptionWaitsOn(NodeTable(), ChoosingOptionFor, Option);
			Button->SetChoice(Value,
							  FText::FromString(UCataclysmEmpireTreeLayout::OptionLabel(
								  Option, Name, Chosen == Option, WaitsOn, Extra == Option ? Granter : FString())),
							  Chosen == Option || Extra == Option, !Name.IsEmpty());
			Button->SetDimmed(!WaitsOn.IsEmpty());
			continue;
		}
		// EACH VIEW WITH ITS POINTS: the list is where a branch's points are read, with the whole tree drawn at once.
		Button->SetChoice(Value,
						  FText::FromString(UCataclysmEmpireTreeLayout::ViewButtonLabel(Value.ToString(),
																					   SpentInView(Value.ToString()))),
						  ShownBranch == Value.ToString(), true);
		Button->SetDimmed(false);
	}
}

FName UCataclysmEmpireTreeWidget::OptionValue(int32 Option)
{
	// A NAME NO VIEW CAN HAVE: a branch's name never begins with a space. `UCataclysmPassiveTreeWidget`'s scheme.
	return FName(*FString::Printf(TEXT(" Option%d"), Option));
}

int32 UCataclysmEmpireTreeWidget::OptionFromValue(FName Value)
{
	const FString Text = Value.ToString();
	if (!Text.StartsWith(TEXT(" Option")))
	{
		return 0;
	}
	return FCString::Atoi(*Text.RightChop(FString(TEXT(" Option")).Len()));
}

TArray<FName> UCataclysmEmpireTreeWidget::ListValues() const
{
	TArray<FName> Values;
	// CONFIRM AND CANCEL WHILE A CAPSTONE'S PURCHASE IS ASKED ABOUT. The owner, 2026-12-02.
	if (!ConfirmingPurchaseOf.IsNone())
	{
		Values.Add(UCataclysmPassiveTreeLayout::ConfirmEntry());
		Values.Add(UCataclysmPassiveTreeLayout::CancelEntry());
		return Values;
	}
	if (ChoosingOptionFor.IsNone())
	{
		for (const FString& View : UCataclysmEmpireTreeLayout::Views())
		{
			Values.Add(FName(*View));
		}
		return Values;
	}
	// THREE FOR A CAPSTONE, TWO FOR AUTO-LOOT.
	const FCataclysmEmpireTreeNodeRow* Offering = UCataclysmEmpireTree::FindNode(NodeTable(), ChoosingOptionFor);
	const TArray<FString> Offered = Offering != nullptr ? UCataclysmEmpireTree::OptionNamesOf(*Offering) : TArray<FString>();
	for (int32 Option = 1; Option <= UCataclysmEmpireTree::CapstoneOptions; ++Option)
	{
		if (!Offered.IsValidIndex(Option - 1) || !Offered[Option - 1].IsEmpty())
		{
			Values.Add(OptionValue(Option));
		}
	}
	// AND BACK, the way out of the options that chooses and spends nothing. The owner, 2026-12-02, of the class tree
	// screen, where the only way out was a click on another node: "it doesn't let you exit the capstone options". This
	// screen had the same fault, and its other node bought a point.
	Values.Add(UCataclysmPassiveTreeLayout::BackEntry());
	return Values;
}

void UCataclysmEmpireTreeWidget::HandleBranchClicked(FName Value)
{
	// FROM ONE OF THE LIST'S OWN BUTTONS, so a press that changes what the list holds rebuilds it on the next frame.
	TGuardValue<bool> FromTheList(bPressingTheList, true);
	PressListEntry(Value);
}

void UCataclysmEmpireTreeWidget::HandleNodeClicked(FName Node)
{
	TouchNode(Node);
}

void UCataclysmEmpireTreeWidget::HandleNodeHovered(FName Node)
{
	// READING A NODE COSTS NOTHING, and not while a capstone's options are being read. The name beside the mark follows
	// the cursor either way, as on the class tree screen: it is one short line beside the graph, and the description
	// below, which is what is read while deciding, is left alone.
	if (!ChoosingOptionFor.IsNone())
	{
		const FName Deciding = LastTouched;
		LastTouched = Node;
		PlaceNodeName();
		LastTouched = Deciding;
		return;
	}
	LastTouched = Node;
	PlaceNodeName();
	ShowDescription();
}

void UCataclysmEmpireTreeWidget::ShowDescription()
{
	if (!DescriptionLabel)
	{
		return;
	}
	DescriptionLabel->SetText(DescriptionText());
	// THE SAME TEXT WHETHER AN OPTION IS BEING CHOSEN OR NOT, so only another node begins at the top.
	UCataclysmPassiveTreeWidget::ShowFromTheTopWhenItIsAnother(
		DescriptionLabel, (ChoosingOptionFor.IsNone() ? LastTouched : ChoosingOptionFor).ToString(), LastDescribed);
}

void UCataclysmEmpireTreeWidget::HandleRespecClicked()
{
	PressRespec();
}

void UCataclysmEmpireTreeWidget::HandleCloseClicked()
{
	if (ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayer()))
	{
		Controller->ToggleEmpireTree();
	}
}

void UCataclysmEmpireTreeWidget::DescribeNodeButton(UCataclysmChoiceButton& Button, FName Node)
{
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
	if (!Row)
	{
		return;
	}

	FCataclysmHeldEmpireTree Tree;
	const bool bHeld = Held(Tree);
	const FCataclysmPassiveAllocation& Spent = Allocation();
	const int32 Points = Spent.PointsIn(Node);

	// DIMMED WHEN IT CANNOT TAKE A POINT, AND STILL CLICKABLE, so a click says why -- the way the class tree screen
	// dims a class not chosen (`UCataclysmChoiceButton::SetDimmed`). A centre capstone awaiting its choice is not
	// dimmed: a click on it offers the options.
	const FString Refusal = bHeld ? UCataclysmEmpireTree::RefusalForSpending(NodeTable(), EdgeTable(), Spent, Node,
																			 *Tree.Bank)
								  : Tree.Why;
	// AND AN EARLIER MILESTONE WHERE IMPERIAL PROWESS'S EXTRA OPTION IS OPEN, which a click offers the same way (issue
	// #2741 slice 8).
	const bool bKeystoneChoice = UCataclysmEmpireTree::OffersAKeystoneChoice(NodeTable(), Spent, Node);
	const bool bAwaitsChoice = bKeystoneChoice || UCataclysmEmpireTree::AwaitsAnOptionChoice(NodeTable(), Spent, Node)
		|| UCataclysmEmpireTree::OffersAnExtraOption(NodeTable(), UCataclysmEmpireTree::LoadEffectTable(), Spent, Node);

	// THE SPENT COUNT ON THE MARK, AND NOTHING ELSE, as on the class tree screen: the name and count are drawn beside the
	// mark of the node hovered or selected (`PlaceNodeName`), and the whole detail goes beside the tree.
	Button.SetChoice(Node, FText::FromString(UCataclysmPassiveTreeLayout::MarkCaption(Points, Row->MaxPoints)), Points > 0,
					 true);
	Button.SetDimmed(!Refusal.IsEmpty() && !bAwaitsChoice);
	// THE MARK IN ITS KIND'S COLOUR, as the approved preview draws it; the label keeps the state's colour.
	// AND DIM WHILE IT SLEEPS: its circle is of a tier the run has not opened (2026-12-30).
	const FString Sleeping =
		UCataclysmEmpireTree::SleepingLine(NodeTable(), Node, UCataclysmGameInstance::OpenTierFor(Context()));
	Button.SetMarkColour(UCataclysmEmpireTreeLayout::MarkColourFor(*Row, !Sleeping.IsEmpty()));
	// A NODE NOT BUILT YET SAYS SO when nothing refuses it, as the class tree's do (issue #3015): it can be bought, and
	// does nothing.
	FString Tip = bAwaitsChoice ? FString()
		: (!Refusal.IsEmpty() ? Refusal
							  : (Row->WaitsOn.IsEmpty() ? FString() : UCataclysmPassiveTree::MarkedNotBuiltYet(Row->NodeName)));
	// A CENTRE CAPSTONE'S CHOSEN OPTION IS NAMED FIRST, "not yet active" while its point is not bought. The owner,
	// 2026-12-02: "yes, show the chosen option and confirm".
	const TArray<FString> Names = UCataclysmEmpireTree::OptionNamesOf(*Row);
	const int32 Chosen = Spent.ChosenOptionIn(Node);
	if (UCataclysmEmpireTree::IsCentreCapstone(NodeTable(), Node) && Names.IsValidIndex(Chosen - 1))
	{
		const FString Said = UCataclysmPassiveTreeLayout::ChosenOptionTip(Names[Chosen - 1], Points >= Row->MaxPoints);
		Tip = Tip.IsEmpty() ? Said : Said + TEXT(" ") + Tip;
	}
	// AND AUTO-LOOT'S, with what a click does, since a bought node's click does nothing else on this screen.
	else if (bKeystoneChoice)
	{
		Tip = Names.IsValidIndex(Chosen - 1)
			? FString::Printf(TEXT("%s is chosen. Click to change it."), *Names[Chosen - 1])
			: FString(TEXT("Nothing is chosen yet, so it does nothing. Click to choose."));
	}
	// A SLEEPING NODE SAYS SO, in the words its detail says it; after the rest, since a chosen option is named first.
	if (!Sleeping.IsEmpty())
	{
		Tip = Tip.IsEmpty() ? Sleeping : Tip + TEXT(" ") + Sleeping;
	}
	Button.SetToolTipText(FText::FromString(Tip));
}

void UCataclysmEmpireTreeWidget::DescribeNodeButtonForTests(UCataclysmChoiceButton& Button, FName Node)
{
	DescribeNodeButton(Button, Node);
}

void UCataclysmEmpireTreeWidget::HoverNodeForTests(FName Node)
{
	HandleNodeHovered(Node);
}

FVector2D UCataclysmEmpireTreeWidget::CanvasSize() const
{
	if (!PanelSizeForTests.IsNearlyZero())
	{
		return PanelSizeForTests;
	}
	if (GraphCanvas)
	{
		const FVector2D Measured = GraphCanvas->GetCachedGeometry().GetLocalSize();
		if (Measured.X > 1.0 && Measured.Y > 1.0)
		{
			return Measured;
		}
	}
	// A COMMON WINDOW until Slate has laid the panel out, the class tree screen's guess.
	return FVector2D(1600.0, 800.0);
}

void UCataclysmEmpireTreeWidget::FitToBranch()
{
	FCataclysmTreeExtent Extent = UCataclysmEmpireTreeLayout::ExtentOf(NodeTable(), ShownBranch);
	// THE WHOLE TREE'S VIEW HOLDS ITS OUTERMOST RING, which is wider than the nodes, so the circle is seen whole.
	if (ShownBranch == UCataclysmEmpireTreeLayout::WholeTreeView)
	{
		Extent = UCataclysmEmpireTreeLayout::WithDecorations(Extent, DecorationTable());
	}
	if (!Extent.bAny)
	{
		return;
	}
	const FVector2D Size = CanvasSize();
	Focus = Extent.Centre();
	Zoom = ShownBranch == UCataclysmEmpireTreeLayout::WholeTreeView
		? UCataclysmPassiveTreeLayout::ZoomToFit(Extent, Size, UCataclysmEmpireTreeLayout::WholeTreeFitMarginPx)
		: UCataclysmPassiveTreeLayout::ZoomToFit(Extent, Size);
	FittedAgainst = Size;
	PlaceGraph();
}

void UCataclysmEmpireTreeWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// THE LIST A PRESS OF ITS OWN CHANGED, rebuilt now that no click of its is being dispatched (`bListRebuildPending`).
	if (bListRebuildPending)
	{
		bListRebuildPending = false;
		RefreshDisplay();
	}

	// FITTED AGAIN WHEN THE PANEL CHANGED SIZE, the class tree screen's issue #1078: the panel follows the window,
	// and a zoom fitted to an older size hides nodes behind the panel's edge.
	const FVector2D Size = CanvasSize();
	if (!Size.Equals(FittedAgainst, 1.0))
	{
		FittedAgainst = Size;
		FitToBranch();
	}
}

void UCataclysmEmpireTreeWidget::ZoomBy(float Notches)
{
	Zoom = UCataclysmPassiveTreeLayout::ZoomAfterNotches(Zoom, Notches);
	PlaceGraph();
}

void UCataclysmEmpireTreeWidget::PanBy(FVector2D Pixels)
{
	Focus -= Pixels / UCataclysmPassiveTreeLayout::ClampZoom(Zoom);
	PlaceGraph();
}

FVector2D UCataclysmEmpireTreeWidget::NodeCentreOnPanel(const FCataclysmEmpireTreeNodeRow& Row) const
{
	// AT THE TREE FILE'S OWN POSITION, through the one focus and zoom every node shares: no branch is rescaled.
	return UCataclysmPassiveTreeLayout::ScreenPositionFor(FVector2D(Row.PositionX, Row.PositionY), Focus, Zoom,
														  CanvasSize());
}

FVector2D UCataclysmEmpireTreeWidget::MarkSizeOnPanel(const FCataclysmEmpireTreeNodeRow& Row) const
{
	return UCataclysmEmpireTreeLayout::MarkSizeFor(Row) * BuiltMarkScale * Zoom;
}

FVector2D UCataclysmEmpireTreeWidget::NodeScreenPositionForTests(FName Node) const
{
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
	return Row ? NodeCentreOnPanel(*Row) : FVector2D::ZeroVector;
}

FVector2D UCataclysmEmpireTreeWidget::NodeMarkSizeForTests(FName Node) const
{
	// `BuiltMarkScale` IS SET BEFORE `BuildGraph` LOOKS FOR A CANVAS, so a headless test, which has none, reads the
	// scale the screen draws with.
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
	return Row ? MarkSizeOnPanel(*Row) : FVector2D::ZeroVector;
}

void UCataclysmEmpireTreeWidget::BuildGraph()
{
	bGraphBuilt = true;
	BuiltMarkScale = UCataclysmEmpireTreeLayout::MarkScaleFor(NodeTable());
	NodeButtons.Reset();
	NodeButtonNames.Reset();
	EdgeImages.Reset();
	EdgeEnds.Reset();
	DecorationPieces.Reset();
	DecorationPieceEnds.Reset();
	DecorationPieceThickness.Reset();
	DecorationLabels.Reset();
	DecorationLabelCentres.Reset();
	DecorationLabelSizes.Reset();
	NodeNameLabel = nullptr;
	ChosenOptionLabels.Reset();
	ChosenOptionLabelNodes.Reset();

	if (!GraphCanvas)
	{
		return;
	}
	GraphCanvas->ClearChildren();
	UClass* ButtonClass = LoadedChoiceButtonClass();
	if (!ButtonClass)
	{
		return;
	}

	// A STRAIGHT PIECE ON THE CANVAS: an image turned to point at its far end, placed by the middle of its left edge, as
	// an edge is. The rings are drawn as many of them and the lines as one each.
	const auto AddPiece = [this](const FLinearColor& Colour) -> UImage*
	{
		UImage* Piece = NewObject<UImage>(this);
		if (!Piece)
		{
			return nullptr;
		}
		Piece->SetColorAndOpacity(Colour);
		Piece->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(GraphCanvas->AddChild(Piece)))
		{
			Placement->SetAnchors(FAnchors(0.0f, 0.0f));
			Placement->SetAlignment(UCataclysmPassiveTreeLayout::EdgePivot());
			Placement->SetAutoSize(false);
		}
		Piece->SetRenderTransformPivot(UCataclysmPassiveTreeLayout::EdgePivot());
		return Piece;
	};

	// THE BUILDER'S DRAWN ELEMENTS, ON THE SIDE OF THE NODES THE BUILDER DRAWS THEM: a canvas draws its children in the
	// order they were added, so the rings and lines (layer below nought) are added before the edges and nodes, and the
	// labels (layer nought or above) after them, where a quadrant's name is drawn over the capstone beside it. Hit-test
	// invisible, so a click passes through them to a mark.
	const auto AddDecorations = [this, &AddPiece](bool bBelowTheNodes)
	{
		const UDataTable* Drawn = DecorationTable();
		if (!Drawn)
		{
			return;
		}
		for (const TPair<FName, uint8*>& Pair : Drawn->GetRowMap())
		{
			const FCataclysmEmpireTreeDecorationRow* Row = reinterpret_cast<const FCataclysmEmpireTreeDecorationRow*>(Pair.Value);
			if (!Row || (Row->Layer < 0) != bBelowTheNodes)
			{
				continue;
			}
			const FLinearColor Colour = UCataclysmEmpireTreeLayout::ColourOf(Row->Colour, Row->Opacity);
			const FVector2D Centre(Row->CentreX, Row->CentreY);
			if (Row->Kind == TEXT("circle"))
			{
				const TArray<FVector2D> Points = UCataclysmEmpireTreeLayout::RingPoints(Centre, Row->Radius);
				for (int32 Index = 0; Index + 1 < Points.Num(); ++Index)
				{
					if (UImage* Piece = AddPiece(Colour))
					{
						DecorationPieces.Add(Piece);
						DecorationPieceEnds.Emplace(Points[Index], Points[Index + 1]);
						DecorationPieceThickness.Add(Row->Thickness);
					}
				}
			}
			else if (Row->Kind == TEXT("line"))
			{
				if (UImage* Piece = AddPiece(Colour))
				{
					DecorationPieces.Add(Piece);
					DecorationPieceEnds.Emplace(Centre, UCataclysmEmpireTreeLayout::LineEnd(*Row));
					DecorationPieceThickness.Add(Row->Thickness);
				}
			}
			else if (UTextBlock* Label = NewObject<UTextBlock>(this))
			{
				Label->SetText(FText::FromString(Row->Text));
				Label->SetColorAndOpacity(FSlateColor(Colour));
				Label->SetVisibility(ESlateVisibility::HitTestInvisible);
				if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(GraphCanvas->AddChild(Label)))
				{
					// CENTRED ON ITS POINT, which is the middle of the builder's box for it.
					Placement->SetAnchors(FAnchors(0.0f, 0.0f));
					Placement->SetAlignment(FVector2D(0.5, 0.5));
					Placement->SetAutoSize(true);
				}
				DecorationLabels.Add(Label);
				DecorationLabelCentres.Add(Centre);
				DecorationLabelSizes.Add(Row->FontSize);
			}
		}
	};
	AddDecorations(/*bBelowTheNodes=*/true);

	// THE EDGES NEXT, SO THE NODES ARE DRAWN OVER THEM.
	for (const TPair<FName, FName>& Edge : UCataclysmEmpireTreeLayout::EdgesOf(NodeTable(), EdgeTable()))
	{
		UImage* Line = AddPiece(EdgeColour);
		if (!Line)
		{
			continue;
		}
		EdgeImages.Add(Line);
		EdgeEnds.Add(Edge);
	}

	for (const FName& Node : ShownNodes())
	{
		UCataclysmChoiceButton* Button = CreateWidget<UCataclysmChoiceButton>(this, ButtonClass);
		if (!Button)
		{
			continue;
		}
		Button->OnChoiceClicked.AddDynamic(this, &UCataclysmEmpireTreeWidget::HandleNodeClicked);
		Button->OnChoiceHovered.AddDynamic(this, &UCataclysmEmpireTreeWidget::HandleNodeHovered);
		// A COUNT TOO WIDE FOR ITS MARK IS CUT, not drawn over the next; the name and count are drawn in full beside the
		// mark of the node hovered or selected.
		Button->SetClipping(EWidgetClipping::ClipToBounds);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(GraphCanvas->AddChild(Button)))
		{
			Placement->SetAnchors(FAnchors(0.0f, 0.0f));
			Placement->SetAlignment(FVector2D(0.5, 0.5));
			Placement->SetAutoSize(false);
		}
		NodeButtons.Add(Button);
		NodeButtonNames.Add(Node);
	}

	// THE LABELS OVER THE NODES, as the builder draws them.
	AddDecorations(/*bBelowTheNodes=*/false);

	// ONE LABEL UNDER EACH CENTRE CAPSTONE'S MARK, for its chosen option, hit-test invisible as the name below is. Made
	// for all four and left empty while none is chosen (`PlaceChosenOptionLabels`). The owner, 2026-12-02.
	for (const FName& Node : ShownNodes())
	{
		if (!UCataclysmEmpireTree::IsCentreCapstone(NodeTable(), Node))
		{
			continue;
		}
		UTextBlock* Label = NewObject<UTextBlock>(this);
		if (!Label)
		{
			continue;
		}
		Label->SetVisibility(ESlateVisibility::Collapsed);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(GraphCanvas->AddChild(Label)))
		{
			// HALFWAY ACROSS ITS TOP EDGE, so `ChosenOptionCaptionPosition` centres it under the mark.
			Placement->SetAnchors(FAnchors(0.0f, 0.0f));
			Placement->SetAlignment(FVector2D(0.5, 0.0));
			Placement->SetAutoSize(true);
		}
		ChosenOptionLabels.Add(Label);
		ChosenOptionLabelNodes.Add(Node);
	}

	// THE NAME OF THE NODE HOVERED OR SELECTED, ADDED LAST SO IT IS DRAWN OVER THE MARKS, and hit-test invisible so a
	// click meant for a mark under it reaches the mark. The class tree screen's label.
	NodeNameLabel = NewObject<UTextBlock>(this);
	if (NodeNameLabel)
	{
		NodeNameLabel->SetVisibility(ESlateVisibility::HitTestInvisible);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(GraphCanvas->AddChild(NodeNameLabel)))
		{
			Placement->SetAnchors(FAnchors(0.0f, 0.0f));
			Placement->SetAlignment(FVector2D(0.0, 0.5));
			Placement->SetAutoSize(true);
		}
	}
}

FString UCataclysmEmpireTreeWidget::NodeNameCaptionText() const
{
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), LastTouched);
	if (!Row)
	{
		return FString();
	}
	// AND A CENTRE CAPSTONE'S CHOSEN OPTION AFTER ITS COUNT: "Foundations of the Empire  0/1: The Aegis of Hope (not yet
	// active)". The owner, 2026-12-02.
	const FString Label = UCataclysmEmpireTreeLayout::NodeLabel(*Row, Allocation().PointsIn(LastTouched));
	const FString Chosen = ChosenOptionCaptionFor(LastTouched);
	return Chosen.IsEmpty() ? Label : FString::Printf(TEXT("%s: %s"), *Label, *Chosen);
}

FString UCataclysmEmpireTreeWidget::ChosenOptionCaptionFor(FName Node) const
{
	// A CENTRE CAPSTONE'S, OR A BOUGHT KEYSTONE'S (Auto-Loot).
	if (!UCataclysmEmpireTree::IsCentreCapstone(NodeTable(), Node)
		&& !UCataclysmEmpireTree::OffersAKeystoneChoice(NodeTable(), Allocation(), Node))
	{
		return FString();
	}
	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
	const TArray<FString> Names = UCataclysmEmpireTree::OptionNamesOf(*Row);
	const int32 Chosen = Allocation().ChosenOptionIn(Node);
	if (!Names.IsValidIndex(Chosen - 1) || Names[Chosen - 1].IsEmpty())
	{
		return FString();
	}
	return UCataclysmPassiveTreeLayout::ChosenOptionCaption(Names[Chosen - 1],
															Allocation().PointsIn(Node) >= Row->MaxPoints);
}

void UCataclysmEmpireTreeWidget::PlaceChosenOptionLabels()
{
	for (int32 Index = 0; Index < ChosenOptionLabels.Num(); ++Index)
	{
		UTextBlock* Label = ChosenOptionLabels[Index];
		const FCataclysmEmpireTreeNodeRow* Row = ChosenOptionLabelNodes.IsValidIndex(Index)
			? UCataclysmEmpireTree::FindNode(NodeTable(), ChosenOptionLabelNodes[Index])
			: nullptr;
		if (!Label || !Row)
		{
			continue;
		}
		const FString Caption = ChosenOptionCaptionFor(ChosenOptionLabelNodes[Index]);
		Label->SetText(FText::FromString(Caption));
		Label->SetVisibility(Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);
		UCataclysmPassiveTreeWidget::PlaceNameUnderAMark(*Label, NodeCentreOnPanel(*Row), MarkSizeOnPanel(*Row),
														 CanvasSize().X);
	}
}

void UCataclysmEmpireTreeWidget::PlaceNodeName()
{
	if (!NodeNameLabel)
	{
		return;
	}
	const FString Caption = NodeNameCaptionText();
	NodeNameLabel->SetText(FText::FromString(Caption));
	NodeNameLabel->SetVisibility(Caption.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::HitTestInvisible);

	const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), LastTouched);
	if (!Row || Caption.IsEmpty())
	{
		return;
	}
	UCataclysmPassiveTreeWidget::PlaceNameBesideAMark(*NodeNameLabel, NodeCentreOnPanel(*Row), MarkSizeOnPanel(*Row),
													  CanvasSize().X);
}

void UCataclysmEmpireTreeWidget::PlaceGraph()
{
	if (!GraphCanvas)
	{
		return;
	}

	const FVector2D Size = CanvasSize();

	// A STRAIGHT PIECE PLACED BETWEEN TWO POINTS OF THE PANEL, as an edge is.
	const auto PlacePiece = [](UImage* Piece, const FVector2D& From, const FVector2D& To, float Thickness)
	{
		FVector2D At;
		FVector2D Extent;
		float Angle = 0.0f;
		UCataclysmPassiveTreeLayout::EdgeGeometry(From, To, Thickness, At, Extent, Angle);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(Piece->Slot))
		{
			Placement->SetPosition(At);
			Placement->SetSize(Extent);
		}
		Piece->SetRenderTransformAngle(Angle);
	};

	for (int32 Index = 0; Index < DecorationPieces.Num(); ++Index)
	{
		UImage* Piece = DecorationPieces[Index];
		if (!Piece || !DecorationPieceEnds.IsValidIndex(Index) || !DecorationPieceThickness.IsValidIndex(Index))
		{
			continue;
		}
		PlacePiece(Piece,
				   UCataclysmPassiveTreeLayout::ScreenPositionFor(DecorationPieceEnds[Index].Key, Focus, Zoom, Size),
				   UCataclysmPassiveTreeLayout::ScreenPositionFor(DecorationPieceEnds[Index].Value, Focus, Zoom, Size),
				   UCataclysmEmpireTreeLayout::DecorationThicknessPx(DecorationPieceThickness[Index], Zoom));
	}

	for (int32 Index = 0; Index < DecorationLabels.Num(); ++Index)
	{
		UTextBlock* Label = DecorationLabels[Index];
		if (!Label || !DecorationLabelCentres.IsValidIndex(Index) || !DecorationLabelSizes.IsValidIndex(Index))
		{
			continue;
		}
		// THE WORDS SCALE WITH THE VIEW, as the builder's do, so a quadrant's name keeps its place against the rings.
		FSlateFontInfo Font = Label->GetFont();
		Font.Size = UCataclysmEmpireTreeLayout::LabelFontSize(DecorationLabelSizes[Index], Zoom);
		Label->SetFont(Font);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(Label->Slot))
		{
			Placement->SetPosition(
				UCataclysmPassiveTreeLayout::ScreenPositionFor(DecorationLabelCentres[Index], Focus, Zoom, Size));
		}
	}

	TMap<FName, FVector2D> Placed;
	Placed.Reserve(NodeButtonNames.Num());
	for (int32 Index = 0; Index < NodeButtons.Num(); ++Index)
	{
		UCataclysmChoiceButton* Button = NodeButtons[Index];
		const FName Node = NodeButtonNames[Index];
		const FCataclysmEmpireTreeNodeRow* Row = UCataclysmEmpireTree::FindNode(NodeTable(), Node);
		if (!Button || !Row)
		{
			continue;
		}
		const FVector2D At = NodeCentreOnPanel(*Row);
		Placed.Add(Node, At);
		const FVector2D Mark = UCataclysmEmpireTreeLayout::MarkSizeFor(*Row);
		if (UCanvasPanelSlot* Placement = Cast<UCanvasPanelSlot>(Button->Slot))
		{
			Placement->SetPosition(At);
			Placement->SetSize(MarkSizeOnPanel(*Row));
		}
		// THE COUNT ON THE MARK SHRINKS WITH IT, in the proportion the class tree screen uses.
		Button->SetLabelScale(static_cast<float>(Mark.Y / UCataclysmPassiveTreeLayout::NodeHeightPx) * BuiltMarkScale * Zoom);
		DescribeNodeButton(*Button, Node);
	}

	for (int32 Index = 0; Index < EdgeImages.Num(); ++Index)
	{
		UImage* Line = EdgeImages[Index];
		if (!Line || !EdgeEnds.IsValidIndex(Index))
		{
			continue;
		}
		const FVector2D* From = Placed.Find(EdgeEnds[Index].Key);
		const FVector2D* To = Placed.Find(EdgeEnds[Index].Value);
		if (!From || !To)
		{
			Line->SetVisibility(ESlateVisibility::Collapsed);
			continue;
		}
		Line->SetVisibility(ESlateVisibility::HitTestInvisible);
		// AS THICK AS A CLASS TREE'S EDGE, SCALED AS THE MARKS ARE, so a line keeps its proportion to the marks it joins.
		PlacePiece(Line, *From, *To, UCataclysmPassiveTreeLayout::MarkEdgeThicknessPx * BuiltMarkScale * Zoom);
	}

	// EACH CENTRE CAPSTONE'S CHOSEN OPTION, UNDER ITS MARK, moved with the view and rewritten with a choice or a purchase.
	PlaceChosenOptionLabels();
	PlaceNodeName();
}

FReply UCataclysmEmpireTreeWidget::NativeOnMouseWheel(const FGeometry& Geometry, const FPointerEvent& Event)
{
	ZoomBy(Event.GetWheelDelta());
	return FReply::Handled();
}

FReply UCataclysmEmpireTreeWidget::NativeOnMouseButtonDown(const FGeometry& Geometry, const FPointerEvent& Event)
{
	// THE RIGHT BUTTON PANS; the left one buys, the class tree screen's rule.
	if (Event.GetEffectingButton() != EKeys::RightMouseButton)
	{
		return FReply::Unhandled();
	}
	bDragging = true;
	DragFrom = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	return FReply::Handled().CaptureMouse(TakeWidget());
}

FReply UCataclysmEmpireTreeWidget::NativeOnMouseMove(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bDragging)
	{
		return FReply::Unhandled();
	}
	const FVector2D Now = Geometry.AbsoluteToLocal(Event.GetScreenSpacePosition());
	PanBy(Now - DragFrom);
	DragFrom = Now;
	return FReply::Handled();
}

FReply UCataclysmEmpireTreeWidget::NativeOnMouseButtonUp(const FGeometry& Geometry, const FPointerEvent& Event)
{
	if (!bDragging || Event.GetEffectingButton() != EKeys::RightMouseButton)
	{
		return FReply::Unhandled();
	}
	bDragging = false;
	return FReply::Handled().ReleaseMouseCapture();
}

FReply UCataclysmEmpireTreeWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// F FITS THE VIEW AGAIN, the way back from a limb panned into.
	if (Event.GetKey() == EKeys::F)
	{
		FitToBranch();
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}
