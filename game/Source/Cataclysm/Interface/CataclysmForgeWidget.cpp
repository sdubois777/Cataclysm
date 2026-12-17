// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmForgeWidget.h"

// The damage types designed for each weapon type, issue #47 slice F4.
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateColorBrush.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/ScrollBox.h"
#include "Components/Spacer.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Interface/CataclysmChoiceButton.h"
// The crafting screen's colours and sizes, crafting slice 1 (issue #2919).
#include "Interface/CataclysmCraftingLook.h"
#include "Styling/SlateTypes.h"
// The dungeons whose timers run out within a craft's days, issue #2857.
#include "Interface/CataclysmEmpireMapLayout.h"
// The enchantment pair an imprint or a drawback change drew, read as the tool tip reads it, issue #47 slice F3.
#include "Interface/CataclysmItemTooltip.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmEquipmentComponent.h"
// A gold amount as a player reads it, issue #2830.
#include "Items/CataclysmDroppedItem.h"
// The affix table, for the affixes a piece can take, issue #47 slice F2.
// A gem's name in the screen's message, issue #46 slice G4.
#include "Items/CataclysmGems.h"
#include "Items/CataclysmInventoryComponent.h"
// The empire tree's player bonuses, whole, for The Soul Forge's and The Master Tinkerer's chances, #47 slice F6.
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmForgeCraft.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"

void UCataclysmForgeWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (CloseButton)
	{
		CloseButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleCloseClicked);
	}
	if (TitleLabel)
	{
		TitleLabel->SetText(FText::FromString(UCataclysmForgeLayout::Title()));
	}
	// THE TABS AND THREE COLUMNS, built once around the Blueprint's bound widgets. Crafting slice 1, issue #2919.
	BuildCraftLayout();
	RefreshDisplay();
}

const UObject* UCataclysmForgeWidget::Context() const
{
	return WorldContextForTests ? WorldContextForTests.Get() : static_cast<const UObject*>(this);
}

FString UCataclysmForgeWidget::TimersRunningOutIn(int32 Days) const
{
	return UCataclysmEmpireMapLayout::TimersRunningOutText(
		UCataclysmGameInstance::EmpireRunFor(Context(), /*bStartIfNone*/ false), Days);
}

FString UCataclysmForgeWidget::WhatTheDaysDid() const
{
	const FString Account = UCataclysmGameInstance::CapitalDaysAccountIn(Context());
	return Account.IsEmpty() ? FString() : TEXT(" ") + Account;
}

void UCataclysmForgeWidget::RefreshDisplay()
{
	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(Context());
	const UCataclysmEquipmentComponent* Equipment = Character ? Character->GetEquipment() : nullptr;
	const UCataclysmInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;

	ShownEntries = UCataclysmForgeLayout::EntriesFor(Equipment, Inventory);
	ShownCombineLevels = UCataclysmForgeLayout::CombineLevelsFor(Inventory);
	ShownGemCombines = UCataclysmForgeLayout::GemCombineActionsFor(Inventory);
	Stones = UCataclysmForgeLayout::StonesLine(Inventory);
	// THE GOLD HELD, the screen's top line (crafting slice 1).
	int64 GoldHeld = 0;
	GoldWords = UCataclysmGameInstance::GoldHeldBy(Context(), GoldHeld) ? ACataclysmDroppedItem::GoldName(GoldHeld) : FString();

	// THE PIECE CHOSEN STAYS CHOSEN while it is listed, so a raised piece shows its next step. A piece that is gone --
	// taken off, put down -- leaves nothing chosen.
	if (bHasChosen && !ShownEntries.ContainsByPredicate(
						  [this](const FCataclysmForgeEntry& Entry) { return Entry.Target == ChosenTarget; }))
	{
		bHasChosen = false;
		CancelThePendingUpgrade();
	}

	const FCataclysmItem* Item = bHasChosen && Character ? UCataclysmForgeCraft::ItemAt(*Character, ChosenTarget) : nullptr;
	if (Item != nullptr)
	{
		const FCataclysmForgeUpgrade Plan = UCataclysmForgeCraft::PlanFor(Context(), ChosenTarget);
		Detail = UCataclysmForgeLayout::DetailFor(*Item, Plan);
		UpgradeWords = UCataclysmForgeLayout::UpgradeButtonText(Plan);
		// AND ITS SOCKETS, with what can be put in or taken out. Issue #46, slice G4.
		const FString Sockets = UCataclysmForgeLayout::SocketsDetailFor(*Item);
		if (!Sockets.IsEmpty())
		{
			Detail += TEXT("\n") + Sockets;
		}
		ShownSocketActions = UCataclysmForgeLayout::SocketActionsFor(*Item, Inventory);
		// AND A SOCKET TO ADD, AND EACH EMPTY SOCKET'S TYPE TO CHANGE. Issue #46, slice G9.
		ShownSocketWorkActions =
			UCataclysmForgeLayout::SocketWorkActionsFor(*Item, UCataclysmForgeCraft::MaxSocketsOf(*Item));
		// AND ITS AFFIXES, with a reroll, a perfecting and a raise for each. Issue #47, slice F1.
		const FString Affixes = UCataclysmForgeLayout::AffixesDetailFor(*Item);
		if (!Affixes.IsEmpty())
		{
			Detail += TEXT("\n") + Affixes;
		}
		ShownAffixActions = UCataclysmForgeLayout::AffixActionsFor(*Item);
		// AND ITS ENCHANTMENTS, under the tool tip's heading, four slots of their own since 2026-12-09.
		const FString Enchantments = UCataclysmForgeLayout::EnchantmentsDetailFor(
			*Item, UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		if (!Enchantments.IsEmpty())
		{
			Detail += TEXT("\n") + Enchantments;
		}
		// AND ONE IMPRINT, AND A DRAWBACK TO CHANGE FOR EACH ENCHANTMENT. Issue #47, slice F3.
		ShownEnchantmentActions = UCataclysmForgeLayout::EnchantmentActionsFor(
			*Item, UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		// AND A SHIFT FOR EACH AFFIX, AND THE CHOOSER FOR ADDING ONE, the choice kept within what the piece can take.
		// Issue #47, slice F2.
		const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
		AddableAffixes = UCataclysmForge::AddableAffixesFor(*Item, AffixTable, UCataclysmItemModifiers::LoadBaseTable());
		AddAffixChosen = AddableAffixes.IsEmpty() ? 0 : FMath::Clamp(AddAffixChosen, 0, AddableAffixes.Num() - 1);
		AddAffixTier = FMath::Clamp(AddAffixTier, 1, UCataclysmItemValues::MaxAffixTier);
		ShownAffixChangeActions = UCataclysmForgeLayout::ShiftActionsFor(*Item);
		ShownAffixChangeActions.Append(
			UCataclysmForgeLayout::AddAffixActionsFor(*Item, AddableAffixes, AddAffixChosen, AddAffixTier, AffixTable));
		const FString Adding =
			UCataclysmForgeLayout::AddAffixDetailFor(*Item, AddableAffixes, AddAffixChosen, AddAffixTier, AffixTable);
		if (!Adding.IsEmpty())
		{
			Detail += TEXT("\n") + Adding;
		}
		// AND A WEAPON'S DAMAGE TYPES, with an infusion and a change for each it can take. Issue #47, slice F4.
		const UDataTable* SkillTable = UCataclysmWeaponSkills::LoadGeneratedTable();
		const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
		const int32 MaxTypes = UCataclysmForge::MaxDamageTypesOf(*Item, SkillTable, BaseTable);
		const FString Types = UCataclysmForgeLayout::DamageTypesDetailFor(*Item, MaxTypes);
		if (!Types.IsEmpty())
		{
			Detail += TEXT("\n") + Types;
		}
		ShownDamageTypeActions = UCataclysmForgeLayout::DamageTypeActionsFor(
			*Item, UCataclysmForge::DamageTypesOpenTo(*Item, SkillTable, BaseTable), MaxTypes);
		// AND THE RESIDUE TOOLS: the two options the next craft uses, and the cleanse. Issue #47, slice F5.
		const int32 Stabilizers = Inventory ? Inventory->CountOfMaterial(FName(UCataclysmForge::ChaosStabilizerRow)) : 0;
		ShardsHeldNow = Inventory ? Inventory->CountOfMaterial(FName(UCataclysmForge::TaintedShardRow)) : 0;
		const int32 Essences = Inventory ? Inventory->CountOfMaterial(FName(UCataclysmForge::PurifiedEssenceRow)) : 0;
		// NEVER MORE THAN IS HELD: a craft that used the options' materials leaves the next one asking for none it lacks.
		Options.TaintedShards = FMath::Clamp(Options.TaintedShards, 0, ShardsHeldNow);
		Options.bChaosStabilizer = Options.bChaosStabilizer && Stabilizers > 0;
		ShownOptionActions = UCataclysmForgeLayout::OptionActionsFor(*Item, Options, Stabilizers, ShardsHeldNow, Essences);
		// AND, FOR A CARRIED PIECE, THE DISMANTLE. Issue #2848, slice S2.
		ShownDismantleActions.Reset();
		const FString Dismantle = UCataclysmForgeLayout::DismantleLabelFor(*Item, ChosenTarget.bWorn);
		if (!Dismantle.IsEmpty())
		{
			ShownDismantleActions.Add({UCataclysmForgeLayout::DismantleButtonName(), Dismantle});
		}
	}
	else
	{
		Detail = Character ? TEXT("Choose a piece to raise.") : TEXT("No character is playing.");
		UpgradeWords = TEXT("Upgrade");
		ShownSocketActions.Reset();
		ShownSocketWorkActions.Reset();
		ShownAffixActions.Reset();
		ShownEnchantmentActions.Reset();
		ShownAffixChangeActions.Reset();
		AddableAffixes.Reset();
		ShownDamageTypeActions.Reset();
		ShownOptionActions.Reset();
		ShownDismantleActions.Reset();
	}

	// THE TAB'S ROWS AND THE CONFIRM'S WORDS, from the lists above (crafting slice 1).
	ComposeRows();
	BuildPieceButtons();
	BuildActionButtons();
	WriteLines();
}

void UCataclysmForgeWidget::BuildPieceButtons()
{
	if (PieceBox == nullptr)
	{
		return;
	}
	PieceBox->ClearChildren();
	TSubclassOf<UCataclysmChoiceButton> ButtonClass = ChoiceButtonClass.LoadSynchronous();
	if (!ButtonClass)
	{
		return;
	}
	for (const FCataclysmForgeEntry& Entry : ShownEntries)
	{
		if (UCataclysmChoiceButton* Button = CreateWidget<UCataclysmChoiceButton>(this, ButtonClass))
		{
			Button->SetChoice(Entry.ButtonName, FText::FromString(Entry.Label),
							  /*bChosen*/ bHasChosen && Entry.Target == ChosenTarget, /*bAvailable*/ true);
			Button->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandlePieceClicked);
			PieceBox->AddChild(Button);
		}
	}
}

void UCataclysmForgeWidget::ComposeRows()
{
	ShownRows.Reset();
	const bool bWorn = bHasChosen && ChosenTarget.bWorn;
	int32 Reasons = 0;

	const auto AddRow = [this](ECataclysmCraftFamily Family, FName ButtonName, const FString& Label, bool bChosen)
	{
		FCataclysmCraftRow Row;
		Row.ButtonName = ButtonName;
		Row.Label = Label;
		Row.Family = Family;
		Row.bChosen = bChosen;
		ShownRows.Add(Row);
	};

	// EACH FAMILY ON THE TAB: its heading, then its actions in the order the screen offered them before tabs, or the
	// reason it offers none, greyed (the coordinating session, 2026-12-17: never an empty column).
	for (const ECataclysmCraftFamily Family : UCataclysmForgeLayout::FamiliesOn(ShownTab))
	{
		FCataclysmCraftRow Heading;
		Heading.Label = UCataclysmForgeLayout::FamilyHeading(Family);
		Heading.Family = Family;
		Heading.bHeading = true;
		Heading.bAvailable = false;
		ShownRows.Add(Heading);
		const int32 Before = ShownRows.Num();

		switch (Family)
		{
		case ECataclysmCraftFamily::ItemLevel:
			if (bHasChosen)
			{
				AddRow(Family, UCataclysmForgeLayout::UpgradeButtonName(), UpgradeWords, bUpgradeAsked);
			}
			break;
		case ECataclysmCraftFamily::Affixes:
			for (const FCataclysmForgeAffixAction& Action : ShownAffixActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			for (const FCataclysmForgeAffixChangeAction& Action : ShownAffixChangeActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			break;
		case ECataclysmCraftFamily::Residue:
			for (const FCataclysmForgeOptionAction& Action : ShownOptionActions)
			{
				// AN OPTION THAT IS ON SHOWS CHOSEN, as it did before tabs.
				const bool bOn = (Action.ButtonName == UCataclysmForgeLayout::StabilizerButtonName() && Options.bChaosStabilizer)
					|| (Action.ButtonName == UCataclysmForgeLayout::ShardsButtonName() && Options.TaintedShards > 0)
					|| Action.ButtonName == PendingSocketAction;
				AddRow(Family, Action.ButtonName, Action.Label, bOn);
			}
			break;
		case ECataclysmCraftFamily::Enchantments:
			for (const FCataclysmForgeEnchantmentAction& Action : ShownEnchantmentActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			break;
		case ECataclysmCraftFamily::DamageTypes:
			for (const FCataclysmForgeDamageTypeAction& Action : ShownDamageTypeActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			break;
		case ECataclysmCraftFamily::Sockets:
			for (const FCataclysmForgeSocketAction& Action : ShownSocketActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			for (const FCataclysmForgeSocketWorkAction& Action : ShownSocketWorkActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			break;
		case ECataclysmCraftFamily::Combine:
			for (const int32 Level : ShownCombineLevels)
			{
				AddRow(Family, UCataclysmForgeLayout::CombineButtonNameFor(Level),
					   UCataclysmForgeLayout::CombineButtonText(Level), /*bChosen*/ false);
			}
			for (const FCataclysmForgeGemCombineAction& Action : ShownGemCombines)
			{
				AddRow(Family, Action.ButtonName, Action.Label, /*bChosen*/ false);
			}
			break;
		case ECataclysmCraftFamily::Dismantle:
			for (const FCataclysmForgeOptionAction& Action : ShownDismantleActions)
			{
				AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
			}
			break;
		default:
			break;
		}

		if (ShownRows.Num() == Before)
		{
			FCataclysmCraftRow Reason;
			Reason.ButtonName = UCataclysmForgeLayout::UnavailableButtonNameFor(Reasons++);
			Reason.Label = UCataclysmForgeLayout::UnavailableReasonFor(Family, bHasChosen, bWorn);
			Reason.Family = Family;
			Reason.bAvailable = false;
			ShownRows.Add(Reason);
		}
	}

	// THE CONFIRM'S WORDS: the action waiting on it, by the label its row shows, and what it will charge.
	ConfirmWords = UCataclysmForgeLayout::ConfirmIdleText;
	if (!IsConfirmWaiting())
	{
		return;
	}
	FString Action = bUpgradeAsked ? UpgradeWords : FString();
	const auto Consider = [this, &Action](FName ButtonName, const FString& Label)
	{
		if (Action.IsEmpty() && ButtonName == PendingSocketAction)
		{
			Action = Label;
		}
	};
	// EVERY LIST, NOT ONLY THE TAB'S: a test presses an action by its seam on whatever tab is shown.
	for (const FCataclysmForgeSocketAction& Each : ShownSocketActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeSocketWorkAction& Each : ShownSocketWorkActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeAffixAction& Each : ShownAffixActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeAffixChangeAction& Each : ShownAffixChangeActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeOptionAction& Each : ShownOptionActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeOptionAction& Each : ShownDismantleActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeDamageTypeAction& Each : ShownDamageTypeActions) { Consider(Each.ButtonName, Each.Label); }
	for (const FCataclysmForgeEnchantmentAction& Each : ShownEnchantmentActions) { Consider(Each.ButtonName, Each.Label); }
	ConfirmWords = UCataclysmForgeLayout::ConfirmButtonText(Action.IsEmpty() ? FString(TEXT("Confirm")) : Action,
															PendingGold, PendingDays);
}

void UCataclysmForgeWidget::SetPendingCost(int64 Gold, int32 Days)
{
	PendingGold = Gold;
	PendingDays = Days;
}

void UCataclysmForgeWidget::BuildActionButtons()
{
	namespace Look = CataclysmCraftingLook;
	TSubclassOf<UCataclysmChoiceButton> ButtonClass = ChoiceButtonClass.LoadSynchronous();

	// THE TABS, one choice button each, the tab shown chosen. Crafting slice 1, issue #2919.
	if (TabRow != nullptr && ButtonClass)
	{
		TabRow->ClearChildren();
		for (const ECataclysmCraftTab Each : UCataclysmForgeLayout::CraftTabs())
		{
			if (UCataclysmChoiceButton* TabButton = CreateWidget<UCataclysmChoiceButton>(this, ButtonClass))
			{
				TabButton->SetChoice(UCataclysmForgeLayout::TabButtonNameFor(Each),
									 FText::FromString(UCataclysmForgeLayout::TabName(Each)),
									 /*bChosen*/ Each == ShownTab, /*bAvailable*/ true);
				TabButton->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandleTabClicked);
				TabRow->AddChild(TabButton);
			}
		}
	}

	if (ActionBox == nullptr)
	{
		return;
	}
	ActionBox->ClearChildren();
	if (!ButtonClass)
	{
		return;
	}

	// THE TAB'S ROWS: a heading or a reason as text, greyed for a reason; an action as a button, as before tabs.
	for (const FCataclysmCraftRow& Row : ShownRows)
	{
		UWidget* Made = nullptr;
		if (Row.bHeading || !Row.bAvailable)
		{
			if (WidgetTree == nullptr)
			{
				continue;
			}
			UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Text->SetText(FText::FromString(Row.Label));
			Text->SetFontSize(Row.bHeading ? Look::HeadingFontPx : Look::ReasonFontPx);
			Text->SetColorAndOpacity(FSlateColor(Row.bHeading ? Look::Heading() : Look::Greyed()));
			Text->SetAutoWrapText(true);
			Made = Text;
		}
		else if (UCataclysmChoiceButton* Button = CreateWidget<UCataclysmChoiceButton>(this, ButtonClass))
		{
			Button->SetChoice(Row.ButtonName, FText::FromString(Row.Label), Row.bChosen, /*bAvailable*/ true);
			Button->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandleActionClicked);
			Made = Button;
		}
		if (Made == nullptr)
		{
			continue;
		}
		UPanelSlot* Placed = ActionBox->AddChild(Made);
		if (UVerticalBoxSlot* RowSlot = Cast<UVerticalBoxSlot>(Placed))
		{
			RowSlot->SetHorizontalAlignment(HAlign_Fill);
			RowSlot->SetPadding(FMargin(0.0f, Row.bHeading ? Look::HeadingGapPx : 0.0f, 0.0f, Look::RowGapPx));
		}
	}
}

void UCataclysmForgeWidget::HandleTabClicked(FName ButtonName)
{
	ECataclysmCraftTab Next = ShownTab;
	if (!UCataclysmForgeLayout::TabForButton(ButtonName, Next))
	{
		return;
	}
	// ANY OTHER PRESS CANCELS THE CRAFT WAITING ON ITS CONFIRM (ruling h), a tab's as a piece's does.
	CancelThePendingUpgrade();
	Message.Reset();
	ShownTab = Next;
	RefreshDisplay();
}

void UCataclysmForgeWidget::HandleConfirmClicked()
{
	// THE SECOND PRESS OF THE CRAFT WAITING, by its own button's name, so it is handled exactly as that press is.
	if (bUpgradeAsked)
	{
		HandleActionClicked(UCataclysmForgeLayout::UpgradeButtonName());
		return;
	}
	if (!PendingSocketAction.IsNone())
	{
		const FName Pending = PendingSocketAction;
		HandleActionClicked(Pending);
	}
}

void UCataclysmForgeWidget::HandleCancelClicked()
{
	CancelThePendingUpgrade();
	Message.Reset();
	RefreshDisplay();
}

namespace CataclysmCraftingScreenBuild
{
	/** A button in the crafting look's three faces, holding one label, which is returned. Crafting slice 1. */
	UButton* MakeButton(UWidgetTree& Tree, const TCHAR* Name, UTextBlock*& OutLabel)
	{
		namespace Look = CataclysmCraftingLook;
		FButtonStyle Style;
		Style.SetNormal(FSlateColorBrush(Look::ButtonNormal()));
		Style.SetHovered(FSlateColorBrush(Look::ButtonHovered()));
		Style.SetPressed(FSlateColorBrush(Look::ButtonPressed()));
		Style.SetDisabled(FSlateColorBrush(Look::Panel()));
		Style.SetNormalPadding(FMargin(Look::ButtonPaddingPx));
		Style.SetPressedPadding(FMargin(Look::ButtonPaddingPx));

		UButton* Button = Tree.ConstructWidget<UButton>(UButton::StaticClass(), FName(Name));
		Button->SetStyle(Style);
		OutLabel = Tree.ConstructWidget<UTextBlock>(UTextBlock::StaticClass(), FName(*(FString(Name) + TEXT("Label"))));
		OutLabel->SetFontSize(Look::ButtonFontPx);
		OutLabel->SetColorAndOpacity(FSlateColor(Look::Ink()));
		OutLabel->SetJustification(ETextJustify::Center);
		Button->SetContent(OutLabel);
		return Button;
	}

	/** A line one rule thick in the edge colour, as the mocks draw under the title and over the preview. */
	UBorder* MakeRule(UWidgetTree& Tree)
	{
		namespace Look = CataclysmCraftingLook;
		UBorder* Rule = Tree.ConstructWidget<UBorder>(UBorder::StaticClass());
		Rule->SetBrushColor(Look::Edge());
		Rule->SetPadding(FMargin(0.0f, Look::RulePx * 0.5f));
		return Rule;
	}

	FSlateChildSize Fill(float Share)
	{
		FSlateChildSize Size(ESlateSizeRule::Fill);
		Size.Value = Share;
		return Size;
	}
}

void UCataclysmForgeWidget::BuildCraftLayout()
{
	namespace Look = CataclysmCraftingLook;
	namespace Build = CataclysmCraftingScreenBuild;

	// ONLY WITH THE BLUEPRINT'S WIDGETS: a headless test has none, and its rows are read off `RowsShown`.
	if (bCraftLayoutBuilt || WidgetTree == nullptr || TitleLabel == nullptr || StonesLabel == nullptr || PieceBox == nullptr
		|| DetailLabel == nullptr || ActionBox == nullptr || MessageLabel == nullptr || CloseButton == nullptr)
	{
		return;
	}
	UPanelWidget* Body = TitleLabel->GetParent();
	if (Body == nullptr)
	{
		return;
	}
	bCraftLayoutBuilt = true;

	// THE BLUEPRINT'S ONE COLUMN IS TAKEN APART. Its title, stones line, detail, message and Close are placed again; its
	// two wrap boxes are replaced by columns, since the mocks list one row under another.
	Body->ClearChildren();
	const auto AddToBody = [Body](UWidget* Child, const FMargin& Padding, bool bFill)
	{
		if (UVerticalBoxSlot* Placed = Cast<UVerticalBoxSlot>(Body->AddChild(Child)))
		{
			Placed->SetPadding(Padding);
			Placed->SetHorizontalAlignment(HAlign_Fill);
			if (bFill)
			{
				Placed->SetSize(Build::Fill(1.0f));
			}
		}
	};

	// THE HEADER: the title, the tabs, and the gold held at the right.
	UHorizontalBox* Header = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TitleLabel->SetFontSize(Look::TitleFontPx);
	TitleLabel->SetColorAndOpacity(FSlateColor(Look::Ink()));
	if (UHorizontalBoxSlot* Placed = Header->AddChildToHorizontalBox(TitleLabel))
	{
		Placed->SetVerticalAlignment(VAlign_Center);
	}
	UHorizontalBox* Tabs = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	TabRow = Tabs;
	if (UHorizontalBoxSlot* Placed = Header->AddChildToHorizontalBox(Tabs))
	{
		Placed->SetSize(Build::Fill(1.0f));
		Placed->SetVerticalAlignment(VAlign_Center);
		Placed->SetPadding(FMargin(Look::ColumnGapPx * 2.0f, 0.0f, 0.0f, 0.0f));
	}
	GoldLabel = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	GoldLabel->SetFontSize(Look::GoldFontPx);
	GoldLabel->SetColorAndOpacity(FSlateColor(Look::Ink()));
	if (UHorizontalBoxSlot* Placed = Header->AddChildToHorizontalBox(GoldLabel))
	{
		Placed->SetVerticalAlignment(VAlign_Center);
	}
	AddToBody(Header, FMargin(0.0f), false);
	AddToBody(Build::MakeRule(*WidgetTree), FMargin(0.0f, Look::HeadingGapPx, 0.0f, 0.0f), false);

	StonesLabel->SetFontSize(Look::HeadingFontPx);
	StonesLabel->SetColorAndOpacity(FSlateColor(Look::Heading()));
	AddToBody(StonesLabel, FMargin(0.0f, Look::RowGapPx, 0.0f, Look::HeadingGapPx), false);

	// THE THREE COLUMNS.
	UHorizontalBox* Columns = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	// THE PIECES, one under another.
	UScrollBox* PieceScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	UVerticalBox* PieceColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	PieceScroll->AddChild(PieceColumn);
	PieceBox = PieceColumn;
	if (UHorizontalBoxSlot* Placed = Columns->AddChildToHorizontalBox(PieceScroll))
	{
		Placed->SetSize(Build::Fill(Look::PiecesShare));
		Placed->SetPadding(FMargin(0.0f, 0.0f, Look::ColumnGapPx, 0.0f));
	}

	// THE ITEM CARD: the piece chosen, in a panel edged as the inventory's is.
	UBorder* CardEdge = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	CardEdge->SetBrushColor(Look::Edge());
	CardEdge->SetPadding(FMargin(Look::RulePx));
	UBorder* Card = WidgetTree->ConstructWidget<UBorder>(UBorder::StaticClass());
	Card->SetBrushColor(Look::Panel());
	Card->SetPadding(FMargin(Look::CardPaddingPx));
	UScrollBox* CardScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	DetailLabel->SetFontSize(Look::RowFontPx);
	DetailLabel->SetColorAndOpacity(FSlateColor(Look::Ink()));
	DetailLabel->SetAutoWrapText(true);
	CardScroll->AddChild(DetailLabel);
	Card->SetContent(CardScroll);
	CardEdge->SetContent(Card);
	if (UHorizontalBoxSlot* Placed = Columns->AddChildToHorizontalBox(CardEdge))
	{
		Placed->SetSize(Build::Fill(Look::CardShare));
		Placed->SetVerticalAlignment(VAlign_Top);
		Placed->SetPadding(FMargin(0.0f, 0.0f, Look::ColumnGapPx, 0.0f));
	}

	// THE ACTIONS, then the preview and the two buttons under them.
	UVerticalBox* Right = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	UScrollBox* ActionScroll = WidgetTree->ConstructWidget<UScrollBox>(UScrollBox::StaticClass());
	UVerticalBox* ActionColumn = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	ActionScroll->AddChild(ActionColumn);
	ActionBox = ActionColumn;
	if (UVerticalBoxSlot* Placed = Right->AddChildToVerticalBox(ActionScroll))
	{
		Placed->SetSize(Build::Fill(1.0f));
	}
	if (UVerticalBoxSlot* Placed = Right->AddChildToVerticalBox(Build::MakeRule(*WidgetTree)))
	{
		Placed->SetPadding(FMargin(0.0f, Look::HeadingGapPx, 0.0f, Look::HeadingGapPx));
	}
	MessageLabel->SetFontSize(Look::PreviewFontPx);
	MessageLabel->SetColorAndOpacity(FSlateColor(Look::Ink()));
	MessageLabel->SetAutoWrapText(true);
	Right->AddChildToVerticalBox(MessageLabel);

	UHorizontalBox* Buttons = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());
	if (UHorizontalBoxSlot* Placed = Buttons->AddChildToHorizontalBox(WidgetTree->ConstructWidget<USpacer>(USpacer::StaticClass())))
	{
		Placed->SetSize(Build::Fill(1.0f));
	}
	UTextBlock* CancelLabel = nullptr;
	CancelButton = Build::MakeButton(*WidgetTree, TEXT("CraftCancel"), CancelLabel);
	CancelLabel->SetText(FText::FromString(UCataclysmForgeLayout::CancelText));
	CancelButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleCancelClicked);
	if (UHorizontalBoxSlot* Placed = Buttons->AddChildToHorizontalBox(CancelButton))
	{
		Placed->SetPadding(FMargin(0.0f, 0.0f, Look::HeadingGapPx, 0.0f));
	}
	UTextBlock* ConfirmWordsLabel = nullptr;
	ConfirmButton = Build::MakeButton(*WidgetTree, TEXT("CraftConfirm"), ConfirmWordsLabel);
	ConfirmLabel = ConfirmWordsLabel;
	ConfirmButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleConfirmClicked);
	Buttons->AddChildToHorizontalBox(ConfirmButton);
	if (UVerticalBoxSlot* Placed = Right->AddChildToVerticalBox(Buttons))
	{
		Placed->SetPadding(FMargin(0.0f, Look::HeadingGapPx, 0.0f, 0.0f));
	}

	if (UHorizontalBoxSlot* Placed = Columns->AddChildToHorizontalBox(Right))
	{
		Placed->SetSize(Build::Fill(Look::ActionsShare));
	}
	AddToBody(Columns, FMargin(0.0f), true);

	// CLOSE, at the bottom right.
	if (UVerticalBoxSlot* Placed = Cast<UVerticalBoxSlot>(Body->AddChild(CloseButton)))
	{
		Placed->SetHorizontalAlignment(HAlign_Right);
		Placed->SetPadding(FMargin(0.0f, Look::HeadingGapPx, 0.0f, 0.0f));
	}
}

void UCataclysmForgeWidget::WriteLines()
{
	if (StonesLabel)
	{
		StonesLabel->SetText(FText::FromString(Stones));
	}
	if (DetailLabel)
	{
		DetailLabel->SetText(FText::FromString(Detail));
	}
	if (MessageLabel)
	{
		MessageLabel->SetText(FText::FromString(Message));
	}
	// AND THE GOLD, AND THE CONFIRM'S WORDS, pressable only while a craft waits on it (crafting slice 1).
	if (GoldLabel)
	{
		GoldLabel->SetText(FText::FromString(GoldWords));
	}
	if (ConfirmLabel)
	{
		ConfirmLabel->SetText(FText::FromString(ConfirmWords));
	}
	if (ConfirmButton)
	{
		ConfirmButton->SetIsEnabled(IsConfirmWaiting());
	}
	if (CancelButton)
	{
		CancelButton->SetIsEnabled(IsConfirmWaiting());
	}
}

void UCataclysmForgeWidget::CancelThePendingUpgrade()
{
	bUpgradeAsked = false;
	bThresholdAsked = false;
	PendingSocketAction = NAME_None;
}

void UCataclysmForgeWidget::HandlePieceClicked(FName ButtonName)
{
	// ANY OTHER PRESS CANCELS THE UPGRADE ASKED FOR (ruling h).
	CancelThePendingUpgrade();
	Message.Reset();

	FCataclysmForgeTarget Target;
	if (UCataclysmForgeLayout::TargetForButton(ButtonName, Target))
	{
		// ANOTHER PIECE STARTS THE ADD-AN-AFFIX CHOOSER AGAIN, at its first affix and tier 1. Issue #47, slice F2.
		if (!(bHasChosen && Target == ChosenTarget))
		{
			AddAffixChosen = 0;
			AddAffixTier = 1;
			// AND THE OPTIONS, which belong to the piece they were asked for (slice F5).
			Options = FCataclysmForgeCraftOptions();
		}
		ChosenTarget = Target;
		bHasChosen = true;
	}
	RefreshDisplay();
}

void UCataclysmForgeWidget::HandleActionClicked(FName ButtonName)
{
	const int32 CombineLevel = UCataclysmForgeLayout::CombineLevelForButton(ButtonName);
	if (CombineLevel != INDEX_NONE)
	{
		CancelThePendingUpgrade();
		FCataclysmForgeCombine Done;
		FString Reason;
		Message = UCataclysmForgeCraft::Combine(Context(), CombineLevel, Done, Reason)
			? FString::Printf(TEXT("Combined two +%d stones into one +%d for %s."), Done.FromLevel, Done.IntoLevel,
							  *ACataclysmDroppedItem::GoldName(Done.Gold))
			: Reason;
		RefreshDisplay();
		return;
	}

	// A GEM COMBINE IS ONE PRESS, as a stone combine is: it changes no item and costs no day. Issue #46, slice G6.
	FCataclysmForgeGemCombineAction GemCombine;
	if (UCataclysmForgeLayout::GemCombineActionForButton(ButtonName, ShownGemCombines, GemCombine))
	{
		CancelThePendingUpgrade();
		FCataclysmForgeGemCombine Done;
		FString Reason;
		Message = UCataclysmForgeCraft::CombineGems(Context(), GemCombine.Gem, GemCombine.Rarity, Done, Reason)
			? FString::Printf(TEXT("Combined two %s (%s) into one %s (%s) for %s."), *UCataclysmGems::NameOf(Done.Gem),
							  *UCataclysmGems::RarityName(Done.From), *UCataclysmGems::NameOf(Done.Gem),
							  *UCataclysmGems::RarityName(Done.Into), *ACataclysmDroppedItem::GoldName(Done.Gold))
			: Reason;
		RefreshDisplay();
		return;
	}

	// A SOCKET ACTION, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND, as an upgrade is. Issue #46, slice G4.
	FCataclysmForgeSocketAction Socketing;
	if (bHasChosen && UCataclysmForgeLayout::SocketActionForButton(ButtonName, ShownSocketActions, Socketing))
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();

		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeSocketing Plan = Socketing.bUnsocket
			? UCataclysmForgeCraft::UnsocketPlanFor(Context(), ChosenTarget, Socketing.Socket)
			: UCataclysmForgeCraft::SocketPlanFor(Context(), ChosenTarget, Socketing.Socket, Socketing.Gem,
												  Socketing.Rarity);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
		const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
			Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Material));
		if (Refusal.IsEmpty() && !Effect.bPossible)
		{
			Refusal = Effect.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			Message = UCataclysmForge::SocketingQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeSocketing Done;
		FString Said;
		const ECataclysmForgeResult Result = Socketing.bUnsocket
			? UCataclysmForgeCraft::UnsocketGem(Context(), ChosenTarget, Socketing.Socket, bThresholdWasAsked, Done, Said, Options)
			: UCataclysmForgeCraft::SocketGem(Context(), ChosenTarget, Socketing.Socket, Socketing.Gem, Socketing.Rarity,
											  bThresholdWasAsked, Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
			Message = FString::Printf(TEXT("%s %s. It cost %s and %d day%s of the run."),
									  Done.bUnsocket ? TEXT("Unsocketed") : TEXT("Socketed"),
									  *UCataclysmGems::NameOf(Done.Gem), *ACataclysmDroppedItem::GoldName(Done.Gold),
									  Done.Days, Done.Days == 1 ? TEXT("") : TEXT("s"))
				+ WhatTheDaysDid();
			break;
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
		RefreshDisplay();
		return;
	}

	// A SOCKET ADDED OR A SOCKET'S TYPE CHANGED, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND, as socketing is.
	// Issue #46, slice G9.
	FCataclysmForgeSocketWorkAction SocketWork;
	if (bHasChosen && UCataclysmForgeLayout::SocketWorkActionForButton(ButtonName, ShownSocketWorkActions, SocketWork))
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();

		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeSocketWork Plan = SocketWork.bAdd
			? UCataclysmForgeCraft::AddSocketPlanFor(Context(), ChosenTarget)
			: UCataclysmForgeCraft::ChangeSocketTypePlanFor(Context(), ChosenTarget, SocketWork.Socket,
															SocketWork.NewType);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
		const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
			Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Material));
		if (Refusal.IsEmpty() && !Effect.bPossible)
		{
			Refusal = Effect.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			Message = UCataclysmForge::SocketWorkQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeSocketWork Done;
		FString Said;
		const ECataclysmForgeResult Result = SocketWork.bAdd
			? UCataclysmForgeCraft::AddSocket(Context(), ChosenTarget, bThresholdWasAsked, Done, Said, Options)
			: UCataclysmForgeCraft::ChangeSocketType(Context(), ChosenTarget, SocketWork.Socket, SocketWork.NewType,
													 bThresholdWasAsked, Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
			Message = (Done.bAdd
				? FString::Printf(TEXT("Added socket %d, a %s socket. It cost %s and %d day%s of the run."),
								  Done.Socket + 1, *UCataclysmGems::SocketTypeName(Done.ToType),
								  *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days, Done.Days == 1 ? TEXT("") : TEXT("s"))
				: FString::Printf(TEXT("Socket %d is now a %s socket. It cost %s and %d day%s of the run."),
								  Done.Socket + 1, *UCataclysmGems::SocketTypeName(Done.ToType),
								  *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days, Done.Days == 1 ? TEXT("") : TEXT("s")))
				+ WhatTheDaysDid();
			break;
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
		RefreshDisplay();
		return;
	}

	// AN AFFIX REROLLED, PERFECTED OR RAISED A TIER, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND, as socket work is.
	// Issue #47, slice F1.
	FCataclysmForgeAffixAction AffixWork;
	if (bHasChosen && UCataclysmForgeLayout::AffixActionForButton(ButtonName, ShownAffixActions, AffixWork))
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();

		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeAffixWork Plan =
			UCataclysmForgeCraft::AffixWorkPlanFor(Context(), ChosenTarget, AffixWork.Craft, AffixWork.Affix);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
		const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
			Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Material));
		if (Refusal.IsEmpty() && !Effect.bPossible)
		{
			Refusal = Effect.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			Message = UCataclysmForge::AffixWorkQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(
					Context(), /*bDrawsARoll=*/Plan.Craft == ECataclysmForgeAffixCraft::RerollValue)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeAffixWork Done;
		FString Said;
		const ECataclysmForgeResult Result = UCataclysmForgeCraft::CraftAffix(
			Context(), ChosenTarget, AffixWork.Craft, AffixWork.Affix, bThresholdWasAsked, Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
		{
			const FString Cost = FString::Printf(TEXT("It cost %s and %d day%s of the run."),
												 *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days,
												 Done.Days == 1 ? TEXT("") : TEXT("s"));
			Message = (Done.Craft == ECataclysmForgeAffixCraft::UpgradeTier
				? FString::Printf(TEXT("Affix %d is tier %d now, its roll kept at %d percent. %s"), Done.Affix + 1,
								  Done.ToTier, UCataclysmForge::RollPercent(Done.ToRoll), *Cost)
				: FString::Printf(TEXT("Affix %d's roll is %d percent of tier %d's range now, from %d. %s"), Done.Affix + 1,
								  UCataclysmForge::RollPercent(Done.ToRoll), Done.ToTier,
								  UCataclysmForge::RollPercent(Done.FromRoll), *Cost))
				+ WhatTheDaysDid();
			break;
		}
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
		RefreshDisplay();
		return;
	}

	// THE ADD-AN-AFFIX CHOOSER'S STEPS ARE ONE PRESS EACH and change nothing but what the chooser shows; an affix shifted
	// or added is asked on its first press and done on its second, as the other affix crafts are. Issue #47, slice F2.
	FCataclysmForgeAffixChangeAction AffixChange;
	if (bHasChosen && UCataclysmForgeLayout::AffixChangeActionForButton(ButtonName, ShownAffixChangeActions, AffixChange))
	{
		const int32 Count = AddableAffixes.Num();
		if (ButtonName == UCataclysmForgeLayout::AddAffixPreviousButtonName()
			|| ButtonName == UCataclysmForgeLayout::AddAffixNextButtonName()
			|| ButtonName == UCataclysmForgeLayout::AddAffixTierDownButtonName()
			|| ButtonName == UCataclysmForgeLayout::AddAffixTierUpButtonName())
		{
			CancelThePendingUpgrade();
			Message.Reset();
			if (Count > 0 && ButtonName == UCataclysmForgeLayout::AddAffixPreviousButtonName())
			{
				AddAffixChosen = (AddAffixChosen + Count - 1) % Count;
			}
			else if (Count > 0 && ButtonName == UCataclysmForgeLayout::AddAffixNextButtonName())
			{
				AddAffixChosen = (AddAffixChosen + 1) % Count;
			}
			else if (ButtonName == UCataclysmForgeLayout::AddAffixTierDownButtonName())
			{
				AddAffixTier = FMath::Max(1, AddAffixTier - 1);
			}
			else if (ButtonName == UCataclysmForgeLayout::AddAffixTierUpButtonName())
			{
				AddAffixTier = FMath::Min(UCataclysmItemValues::MaxAffixTier, AddAffixTier + 1);
			}
			RefreshDisplay();
			return;
		}

		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();
		const FName Adding = !AffixChange.bShift && AddableAffixes.IsValidIndex(AddAffixChosen)
			? AddableAffixes[AddAffixChosen]
			: NAME_None;

		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeAffixChange Plan = AffixChange.bShift
			? UCataclysmForgeCraft::ShiftAffixPlanFor(Context(), ChosenTarget, AffixChange.Affix)
			: UCataclysmForgeCraft::AddAffixPlanFor(Context(), ChosenTarget, Adding, AddAffixTier);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
		const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
			Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Material));
		if (Refusal.IsEmpty() && !Effect.bPossible)
		{
			Refusal = Effect.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			Message = UCataclysmForge::AffixChangeQuestion(Plan, AffixTable)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/!Plan.bShift)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeAffixChange Done;
		FString Said;
		const ECataclysmForgeResult Result = AffixChange.bShift
			? UCataclysmForgeCraft::ShiftAffix(Context(), ChosenTarget, AffixChange.Affix, bThresholdWasAsked, Done, Said, Options)
			: UCataclysmForgeCraft::AddAffix(Context(), ChosenTarget, Adding, AddAffixTier, bThresholdWasAsked, Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
		{
			const FString Cost = FString::Printf(TEXT("It cost %s and %d day%s of the run."),
												 *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days,
												 Done.Days == 1 ? TEXT("") : TEXT("s"));
			Message = (Done.bShift
				? FString::Printf(TEXT("Affix %d is %s now, tier %d kept. %s"), Done.Affix + 1,
								  *UCataclysmForge::AffixNameOf(Done.ToRow, AffixTable), Done.Tier, *Cost)
				: FString::Printf(TEXT("Added %s at tier %d as affix %d; the piece is %s now. %s"),
								  *UCataclysmForge::AffixNameOf(Done.ToRow, AffixTable), Done.Tier, Done.Affix + 1,
								  *UCataclysmGems::RarityName(Done.ToRarity), *Cost))
				+ WhatTheDaysDid();
			break;
		}
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
		RefreshDisplay();
		return;
	}

	// THE OPTIONS ARE ONE PRESS EACH AND CHANGE NOTHING BUT WHAT THE NEXT CRAFT USES: the Stabilizer on and off, and the
	// Shards one more each press, back to none after the number held. Issue #47, slice F5.
	if (bHasChosen && (ButtonName == UCataclysmForgeLayout::StabilizerButtonName()
					   || ButtonName == UCataclysmForgeLayout::ShardsButtonName()))
	{
		CancelThePendingUpgrade();
		Message.Reset();
		if (ButtonName == UCataclysmForgeLayout::StabilizerButtonName())
		{
			Options.bChaosStabilizer = !Options.bChaosStabilizer;
		}
		else
		{
			Options.TaintedShards = (FMath::Max(0, Options.TaintedShards) + 1) % (FMath::Max(0, ShardsHeldNow) + 1);
		}
		RefreshDisplay();
		return;
	}

	// THE DISMANTLE, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND: the piece is destroyed. Issue #2848, slice S2.
	if (bHasChosen && ButtonName == UCataclysmForgeLayout::DismantleButtonName())
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		CancelThePendingUpgrade();
		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeDismantle Plan = UCataclysmForgeCraft::DismantlePlanFor(Context(), ChosenTarget);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(Context());
			const FCataclysmItem* Item = Character ? UCataclysmForgeCraft::ItemAt(*Character, ChosenTarget) : nullptr;
			PendingSocketAction = ButtonName;
			// A DISMANTLE COSTS NOTHING AND NO DAYS PASS.
			SetPendingCost(0, 0);
			Message = UCataclysmForge::DismantleQuestion(
				Plan, Item != nullptr ? UCataclysmForge::NameOf(*Item, UCataclysmItemModifiers::LoadBaseTable(),
																 UCataclysmDropRoll::LoadAffixTable())
									  : FString(TEXT("this piece")));
			RefreshDisplay();
			return;
		}
		FCataclysmForgeDismantle Done;
		FString Said;
		const bool bDone = UCataclysmForgeCraft::Dismantle(Context(), ChosenTarget, Done, Said) == ECataclysmForgeResult::Done;
		Message = bDone ? FString::Printf(TEXT("Dismantled. It gave %s."), *UCataclysmForge::DismantleGiven(Done)) : Said;
		if (bDone)
		{
			// THE PIECE IS GONE, so nothing stays chosen.
			bHasChosen = false;
		}
		RefreshDisplay();
		return;
	}

	// THE CLEANSE, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND. No option applies to it. Issue #47, slice F5.
	if (bHasChosen && ButtonName == UCataclysmForgeLayout::CleanseButtonName())
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		CancelThePendingUpgrade();
		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeCleanse Plan = UCataclysmForgeCraft::CleansePlanFor(Context(), ChosenTarget);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			// A CLEANSE TAKES NO OPTION, so its plan's gold and days are what it charges.
			SetPendingCost(Plan.Gold, Plan.Days);
			Message = UCataclysmForge::CleanseQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, {})
				+ UCataclysmForge::CleanseCostsText(Plan)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ TimersRunningOutIn(Plan.Days);
			RefreshDisplay();
			return;
		}
		FCataclysmForgeCleanse Done;
		FString Said;
		Message = UCataclysmForgeCraft::Cleanse(Context(), ChosenTarget, Done, Said) == ECataclysmForgeResult::Done
			? FString::Printf(TEXT("The residue is %d now, from %d. It cost %s and %d day%s of the run."),
							  FMath::RoundToInt(Done.ResidueAfter), FMath::RoundToInt(Done.ResidueBefore),
							  *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days, Done.Days == 1 ? TEXT("") : TEXT("s"))
				+ WhatTheDaysDid()
			: Said;
		RefreshDisplay();
		return;
	}

	// A DAMAGE TYPE INFUSED OR CHANGED, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND, as the other crafts are. Issue
	// #47, slice F4.
	FCataclysmForgeDamageTypeAction DamageTypeWork;
	if (bHasChosen && UCataclysmForgeLayout::DamageTypeActionForButton(ButtonName, ShownDamageTypeActions, DamageTypeWork))
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();

		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeDamageTypeWork Plan =
			UCataclysmForgeCraft::DamageTypeWorkPlanFor(Context(), ChosenTarget, DamageTypeWork.Craft, DamageTypeWork.Type);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
		const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
			Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Material));
		if (Refusal.IsEmpty() && !Effect.bPossible)
		{
			Refusal = Effect.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			Message = UCataclysmForge::DamageTypeQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeDamageTypeWork Done;
		FString Said;
		const ECataclysmForgeResult Result = UCataclysmForgeCraft::CraftDamageType(
			Context(), ChosenTarget, DamageTypeWork.Craft, DamageTypeWork.Type, bThresholdWasAsked, Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
		{
			const FString Cost = FString::Printf(TEXT("It cost %s and %d day%s of the run."),
												 *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days,
												 Done.Days == 1 ? TEXT("") : TEXT("s"));
			Message = (Done.Craft == ECataclysmForgeDamageTypeCraft::Change
				? FString::Printf(TEXT("%s is %s now. %s"), *Done.FromType.ToString(), *Done.ToType.ToString(), *Cost)
				: FString::Printf(TEXT("The weapon carries %s now. %s"), *Done.ToType.ToString(), *Cost))
				+ WhatTheDaysDid();
			break;
		}
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
		RefreshDisplay();
		return;
	}

	// AN ENCHANTMENT IMPRINTED OR A DRAWBACK CHANGED, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND, as a socket's
	// work is. Issue #47, slice F3.
	FCataclysmForgeEnchantmentAction EnchantmentWork;
	if (bHasChosen
		&& UCataclysmForgeLayout::EnchantmentActionForButton(ButtonName, ShownEnchantmentActions, EnchantmentWork))
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();

		FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
		const FCataclysmForgeEnchantmentWork Plan = EnchantmentWork.bImprint
			? UCataclysmForgeCraft::ImprintPlanFor(Context(), ChosenTarget)
			: UCataclysmForgeCraft::ChangeNegativePlanFor(Context(), ChosenTarget, EnchantmentWork.Index);
		if (Refusal.IsEmpty() && !Plan.bPossible)
		{
			Refusal = Plan.Refusal;
		}
		// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
		const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
			Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Material));
		if (Refusal.IsEmpty() && !Effect.bPossible)
		{
			Refusal = Effect.Refusal;
		}
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			// AND THE MASTER TINKERER'S CHANCE WHEN IT IS HELD, never the outcome (#47 slice F6, R8).
			Message = UCataclysmForge::EnchantmentWorkQuestion(Plan, EnchantmentWork.Named)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ UCataclysmForge::MilestoneChanceText(
					UCataclysmGameInstance::EmpireTreePlayerBonusesFor(this).EnchantCriticalChance, /*bUpgrade=*/false)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeEnchantmentWork Done;
		FString Said;
		const ECataclysmForgeResult Result = EnchantmentWork.bImprint
			? UCataclysmForgeCraft::Imprint(Context(), ChosenTarget, bThresholdWasAsked, Done, Said, Options)
			: UCataclysmForgeCraft::ChangeNegative(Context(), ChosenTarget, EnchantmentWork.Index, bThresholdWasAsked,
												   Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
		{
			// THE PAIR DRAWN, AS THE TOOL TIP READS IT.
			const TArray<FString> Lines = UCataclysmItemTooltip::EnchantmentLines(
				Done.Drawn, UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
				UCataclysmDropRoll::LoadNegativeEnchantmentTable());
			const FString Positive = Lines.IsValidIndex(0) ? Lines[0] : Done.Drawn.Positive.ToString();
			const FString Drawback = Lines.IsValidIndex(1) ? Lines[1] : Done.Drawn.Negative.ToString();
			const FString Cost = FString::Printf(TEXT("It cost %s and %d day%s of the run."),
												 *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days,
												 Done.Days == 1 ? TEXT("") : TEXT("s"));
			Message = (Done.bImprint
				? FString::Printf(TEXT("Imprinted %s (%s). The piece is now %s. %s"), *Positive, *Drawback,
								  *UCataclysmGems::RarityName(Done.RarityAfter), *Cost)
				: FString::Printf(TEXT("%s now carries %s. %s"), *Positive, *Drawback, *Cost))
				+ WhatTheDaysDid();
			break;
		}
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
		RefreshDisplay();
		return;
	}

	if (ButtonName != UCataclysmForgeLayout::UpgradeButtonName())
	{
		return;
	}

	if (!bHasChosen)
	{
		Message = TEXT("Choose a piece to raise first.");
		RefreshDisplay();
		return;
	}

	// A PRESS THE RULES WOULD REFUSE SAYS SO ON THE FIRST PRESS AND ASKS FOR NO SECOND, the respec's way.
	FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
	const FCataclysmForgeUpgrade Plan = UCataclysmForgeCraft::PlanFor(Context(), ChosenTarget);
	if (Refusal.IsEmpty() && !Plan.bPossible)
	{
		Refusal = Plan.Refusal;
	}
	// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5).
	const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
		Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
			UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
			UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, Plan.Stone));
	if (Refusal.IsEmpty() && !Effect.bPossible)
	{
		Refusal = Effect.Refusal;
	}
	if (!Refusal.IsEmpty())
	{
		CancelThePendingUpgrade();
		Message = Refusal;
		RefreshDisplay();
		return;
	}

	// THE FIRST PRESS SAYS WHAT IT COSTS.
	if (!bUpgradeAsked)
	{
		bUpgradeAsked = true;
		SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
		// AND THE SOUL FORGE'S CHANCE WHEN IT IS HELD, never the outcome (#47 slice F6, R8).
		// AND THE DUNGEONS WHOSE TIMERS RUN OUT WITHIN ITS DAYS, last, issue #2857.
		Message = UCataclysmForge::UpgradeQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Stone)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Stone, Plan.StonesNeeded, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ UCataclysmForge::MilestoneChanceText(
					UCataclysmGameInstance::EmpireTreePlayerBonusesFor(this).UpgradeExtraLevelChance, /*bUpgrade=*/true)
				+ TimersRunningOutIn(Effect.Days);
		RefreshDisplay();
		return;
	}

	FCataclysmForgeUpgrade Done;
	FString Said;
	const ECataclysmForgeResult Result =
		UCataclysmForgeCraft::Upgrade(Context(), ChosenTarget, bThresholdAsked, Done, Said, Options);
	switch (Result)
	{
	case ECataclysmForgeResult::AsksAboutTheThreshold:
		// THE THRESHOLD QUESTION, AND THE NEXT PRESS CROSSES (ruling e).
		bThresholdAsked = true;
		Message = Said + TEXT(" Press Upgrade again to go on.");
		break;
	case ECataclysmForgeResult::Done:
		CancelThePendingUpgrade();
		// AND WHAT ITS DAYS DID, when they did anything, issue #2857.
		Message = FString::Printf(TEXT("Raised to +%d. It cost %s and %d day%s of the run."), Done.ToLevel,
								  *ACataclysmDroppedItem::GoldName(Done.Gold), Done.Days,
								  Done.Days == 1 ? TEXT("") : TEXT("s"))
			+ WhatTheDaysDid();
		break;
	case ECataclysmForgeResult::Refused:
	default:
		CancelThePendingUpgrade();
		Message = Said;
		break;
	}
	RefreshDisplay();
}

void UCataclysmForgeWidget::HandleCloseClicked()
{
	CancelThePendingUpgrade();
	if (ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayer()))
	{
		Controller->ToggleForge();
	}
}
