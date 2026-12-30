// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmForgeWidget.h"

// The damage types designed for each weapon type, issue #47 slice F4.
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "Algo/Count.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Border.h"
#include "Components/Button.h"
#include "Components/CheckBox.h"
#include "Components/EditableTextBox.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/PanelWidget.h"
#include "Components/SizeBox.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Brushes/SlateRoundedBoxBrush.h"
// An affix's row, for the tier it starts at, issue #2915.
#include "Data/CataclysmDataRows.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmCraftActionRow.h"
#include "Interface/CataclysmCraftCardRow.h"
#include "Interface/CataclysmCraftLine.h"
#include "Interface/CataclysmCraftPiece.h"
#include "Interface/CataclysmCraftTab.h"
// The colours and sizes the crafting screen sets while it runs.
#include "Interface/CataclysmCraftingLook.h"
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
#include "Framework/Application/SlateApplication.h"

void UCataclysmForgeWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();
	MakeEnchantmentFinder();
}

FReply UCataclysmForgeWidget::NativeOnPreviewKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// ESCAPE GIVES THE KEYS BACK TO THE GAME AT ONCE, before the box answers it: the engine's own answer moves the focus to
	// the box's frame, which still counts as the box being typed into. Pressed again, it closes the screen as ever.
	if (Event.GetKey() == EKeys::Escape && EnchantmentSearchBox && EnchantmentSearchBox->HasKeyboardFocus())
	{
		FSlateApplication::Get().SetAllUserFocusToGameViewport();
		return FReply::Handled();
	}
	return Super::NativeOnPreviewKeyDown(Geometry, Event);
}

FReply UCataclysmForgeWidget::NativeOnKeyDown(const FGeometry& Geometry, const FKeyEvent& Event)
{
	// A KEY PRESSED WHILE THE SEARCH BOX IS TYPED INTO STOPS HERE. The box answers every key that types a character; what it
	// leaves, Tab, the function keys and a letter held with Alt among them, would go on to the game behind the screen.
	if (EnchantmentSearchBox && EnchantmentSearchBox->HasKeyboardFocus())
	{
		return FReply::Handled();
	}
	return Super::NativeOnKeyDown(Geometry, Event);
}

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
	// CANCEL AND CONFIRM, which are `WBP_CraftingScreen`'s own buttons.
	if (CancelButton)
	{
		CancelButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleCancelClicked);
	}
	if (ConfirmButton)
	{
		ConfirmButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleConfirmClicked);
	}
	// THE HEAD'S BACK, beside a selected affix's or socket's title (the owner, 2026-12-18).
	if (ViewBackButton)
	{
		ViewBackButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleViewBackClicked);
	}
	// THE BUTTON UNDER THE RARITY BOXES (2026-12-18).
	if (DismantleCheckedButton)
	{
		DismantleCheckedButton->OnClicked.AddUniqueDynamic(this, &UCataclysmForgeWidget::HandleDismantleCheckedClicked);
	}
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
	// THE LISTS' INSET FROM THEIR SCROLL BARS (2026-12-18). THE FRAMED CARD DOES NOT TAKE IT ON ITS SLOT (ruled
	// 2026-12-18): its frame reaches the column's right edge, x 1081 at 1920 by 1080 as the mocks draw it, and its words
	// keep their gap inside the frame's padding; with the inset on the slot it ended 24 px short in run 2's captures. On
	// the Learned tab, where the card is a list with no frame, `BuildCard` gives it the inset as its own padding. Set to
	// none here for a screen generated while the slot carried it. THE PIECES AND THE ACTIONS take it row by row, a piece
	// and an action row inside their ground and a heading, a line or a text on its own slot, so a chosen row's ground
	// keeps the list's whole width (the mock comparison of run 4 found the chosen piece's 24 px narrower while the lists
	// carried it). Their own slots are set to none, for a screen generated while they carried it. The column header over
	// the actions takes it as the rows' columns do. Here rather than in `NativeConstruct`, which a test's screen never
	// receives.
	UCataclysmForgeLayout::SetRightPadding(PieceBox, 0.0f);
	UCataclysmForgeLayout::SetRightPadding(CardFrame, 0.0f);
	UCataclysmForgeLayout::SetRightPadding(ActionBox, 0.0f);
	UCataclysmForgeLayout::InsetFromScrollBar(ActionHeader, CataclysmCraftingLook::ActionPaddingXPx);

	const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(Context());
	const UCataclysmEquipmentComponent* Equipment = Character ? Character->GetEquipment() : nullptr;
	const UCataclysmInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;

	// ON THE DISMANTLE TAB, WHAT IS CARRIED ONLY (`4_dismantle.png`): a worn piece chosen on another tab is then not
	// listed, so it stops being chosen below.
	ShownEntries = UCataclysmForgeLayout::EntriesOn(ShownTab, UCataclysmForgeLayout::EntriesFor(Equipment, Inventory));
	ShownCombineLevels = UCataclysmForgeLayout::CombineLevelsFor(Inventory);
	ShownGemCombines = UCataclysmForgeLayout::GemCombineActionsFor(Inventory);
	Stones = UCataclysmForgeLayout::StonesLine(Inventory);
	// THE GOLD HELD, the screen's top line (crafting slice 1).
	int64 GoldHeld = 0;
	// WHAT CAN BE USED, and on one more line what the run's tier has not opened (2026-12-30).
	GoldWords = UCataclysmGameInstance::GoldHeldBy(Context(), GoldHeld)
		? UCataclysmGameInstance::WithTheGoldClosedLine(Context(), ACataclysmDroppedItem::GoldName(GoldHeld))
		: FString();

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
		// THE CARD'S SECTIONS, and under them only what they do not show (crafting screen slice 2a). NOT THE SENTENCE
		// ABOUT RAISING THE PIECE, which the mocks' card does not have and the upgrade's row and the foot's preview already
		// say (the forge's mock comparison, 2026-12-18); `Detail` keeps it.
		ShownCard = UCataclysmForgeLayout::CardFor(*Item, UCataclysmForgeCraft::MaxSocketsOf(*Item),
												   UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
												   UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		CardNote.Reset();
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
		TArray<int32> KnownTiers;
		for (const FCataclysmRolledAffix& Rolled : Item->Affixes)
		{
			KnownTiers.Add(UCataclysmForgeCraft::KnownAffixTierFor(Context(), Rolled.Affix));
		}
		ShownAffixActions = UCataclysmForgeLayout::AffixActionsFor(*Item, KnownTiers);
		ShownKnownTiers = KnownTiers;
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
		// AND THE ROW FOR A CHOSEN ENCHANTMENT, the choice kept while the piece can still take it. Crafting slice 4, issue
		// #2919; from a list since 2026-12-30, which stays open on the Enchanter tab while the row is offered.
		{
			const UDataTable* Positives = UCataclysmDropRoll::LoadPositiveEnchantmentTable();
			OfferedEnchantments = UCataclysmForgeCraft::ChosenEnchantmentsFor(Context(), *Item);
			if (!OfferedEnchantments.Contains(EnchantmentPicked))
			{
				EnchantmentPicked = NAME_None;
			}
			const TArray<FCataclysmForgeEnchantmentAction> Choosing = UCataclysmForgeLayout::ChosenEnchantmentActionsFor(
				*Item, OfferedEnchantments, EnchantmentPicked, Positives);
			ShownEnchantmentActions.Append(Choosing);
			bEnchantmentListOpen =
				bEnchantmentListOpen && ShownTab == ECataclysmCraftTab::Enchanter && !Choosing.IsEmpty();
			EnchantmentChoices.Reset();
			if (bEnchantmentListOpen)
			{
				EnchantmentChoices = UCataclysmForgeLayout::EnchantmentChoicesFor(OfferedEnchantments, Positives);
			}
			NarrowEnchantments();
			const FString Fitting = UCataclysmForgeLayout::ChosenEnchantmentDetailFor(*Item, OfferedEnchantments);
			if (!Fitting.IsEmpty())
			{
				Detail += TEXT("\n") + Fitting;
				CardNote = Fitting;
			}
		}
		// AND A SHIFT FOR EACH AFFIX, AND THE CHOOSER FOR ADDING ONE, the choice kept within what the piece can take and
		// the character has learned, always at its lowest tier. Issue #47, slice F2; crafting slice 3, issue #2919.
		const UDataTable* AffixTable = UCataclysmDropRoll::LoadAffixTable();
		AddableAffixes = UCataclysmForgeCraft::LearnedAddableAffixesFor(Context(), *Item);
		// THE AFFIX CHOSEN FROM THE LIST STAYS CHOSEN while the piece can still take it (2026-12-18); until one is, the
		// add row names none and its cost is read for the first plain one the piece can take.
		AddAffixChosen = AddAffixPicked.IsNone() ? INDEX_NONE : AddableAffixes.IndexOfByKey(AddAffixPicked);
		if (AddAffixChosen == INDEX_NONE)
		{
			AddAffixPicked = NAME_None;
			// THE FIRST PLAIN ONE, since a hybrid costs more (issue #2915); the first of all when only hybrids are learned.
			const auto StartsAtTierOne = [AffixTable](FName Each)
			{
				return UCataclysmItemValues::LowestTierOf(AffixTable->FindRow<FCataclysmAffixRow>(
						   Each, TEXT("UCataclysmForgeWidget::RefreshDisplay"), /*bWarnIfMissing=*/false)) == 1;
			};
			AddAffixChosen =
				FMath::Max(0, AffixTable != nullptr ? AddableAffixes.IndexOfByPredicate(StartsAtTierOne) : INDEX_NONE);
		}
		ShownAffixChangeActions = UCataclysmForgeLayout::ShiftActionsFor(*Item);
		const TArray<FCataclysmForgeAffixChangeAction> AddRow = UCataclysmForgeLayout::AddAffixActionsFor(
			*Item, AddableAffixes, AddAffixPicked.IsNone() ? INDEX_NONE : AddAffixChosen, AffixTable);
		ShownAffixChangeActions.Append(AddRow);
		const FString Adding = UCataclysmForgeLayout::AddAffixDetailFor(*Item, AddableAffixes, AddAffixChosen, AffixTable);
		if (!Adding.IsEmpty())
		{
			Detail += TEXT("\n") + Adding;
		}
		// THE LIST, while it is open on the Forge tab and the piece is offered the add row; closed otherwise.
		bAddAffixListOpen = bAddAffixListOpen && ShownTab == ECataclysmCraftTab::Forge && !AddRow.IsEmpty()
			&& !AddableAffixes.IsEmpty();
		ShownAddAffixChoices.Reset();
		if (bAddAffixListOpen)
		{
			ShownAddAffixChoices = UCataclysmForgeLayout::AddAffixChoicesFor(
				*Item, UCataclysmForgeCraft::LearnedAffixesFor(Context()),
				UCataclysmForge::SlotOf(*Item, UCataclysmItemModifiers::LoadBaseTable()), AddableAffixes);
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
		// IN THE CARD AS A SECTION OF ITS OWN, the one part of the old sentence nothing else shows (2026-12-18).
		ShownCard.Lines.Append(UCataclysmForgeLayout::DamageTypesCardLinesFor(*Item, MaxTypes));
		// ONE ROW FOR THE TYPE THE PLAYER CHOOSES, which opens the list of the open types (the owner, 2026-12-18). The
		// type chosen from it stays chosen while the weapon still lacks it; the list stays open on the Enchanter tab
		// while the row is offered.
		ShownDamageTypesOpen = UCataclysmForge::DamageTypesOpenTo(*Item, SkillTable, BaseTable);
		if (!ShownDamageTypesOpen.Contains(DamageTypePicked))
		{
			DamageTypePicked = NAME_None;
		}
		ShownDamageTypeActions =
			UCataclysmForgeLayout::DamageTypeActionsFor(*Item, ShownDamageTypesOpen, MaxTypes, DamageTypePicked);
		bDamageTypeListOpen = bDamageTypeListOpen && ShownTab == ECataclysmCraftTab::Enchanter
			&& ShownDamageTypeActions.ContainsByPredicate([](const FCataclysmForgeDamageTypeAction& Each)
														  { return Each.ButtonName == UCataclysmForgeLayout::InfuseChosenTypeButtonName(); });
		// AND EVERY BASE OF THE PIECE'S KIND, the one it has first. Change Base, 2026-12-30.
		ShownBaseActions = UCataclysmForgeLayout::BaseActionsFor(*Item, BaseTable, AffixTable);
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
		// THE PART SELECTED STAYS SELECTED BY ITS PLACE while the piece has it and its tab is shown (the owner,
		// 2026-12-18): a craft that changes it leaves the view on the changed part, which the view's words then name.
		if (ShownTab != ECataclysmCraftTab::Forge || !Item->Affixes.IsValidIndex(SelectedAffix))
		{
			SelectedAffix = INDEX_NONE;
		}
		if (ShownTab != ECataclysmCraftTab::Jeweler || !Item->Sockets.IsValidIndex(SelectedSocket))
		{
			SelectedSocket = INDEX_NONE;
		}
		if (SelectedAffix != INDEX_NONE)
		{
			// THE ADD-AN-AFFIX LIST AND AN AFFIX'S VIEW ARE NOT OPEN TOGETHER: each replaces the opening view.
			bAddAffixListOpen = false;
			ShownAddAffixChoices.Reset();
		}
		SelectedRolled = Item->Affixes.IsValidIndex(SelectedAffix) ? Item->Affixes[SelectedAffix] : FCataclysmRolledAffix();
		bShownExalted = Item->bExalted;
		bShownFilledSocket = Item->Sockets.IsValidIndex(SelectedSocket) && !Item->Sockets[SelectedSocket].Gem.IsNone();
		ViewTitle.Reset();
		ViewNote.Reset();
		bViewBack = false;
		if (SelectedAffix != INDEX_NONE)
		{
			const FCataclysmCraftLine* Shown = ShownCard.Lines.FindByPredicate(
				[this](const FCataclysmCraftLine& Each) { return Each.AffixIndex == SelectedAffix; });
			ViewTitle = Shown != nullptr ? Shown->Left : SelectedRolled.Affix.ToString();
			ViewNote = UCataclysmForgeLayout::AffixViewNote(
				SelectedRolled, bShownExalted,
				ShownKnownTiers.IsValidIndex(SelectedAffix) ? ShownKnownTiers[SelectedAffix] : 0);
			bViewBack = true;
		}
		else if (SelectedSocket != INDEX_NONE)
		{
			ViewTitle = UCataclysmForgeLayout::SocketViewTitle(*Item, SelectedSocket);
			bViewBack = true;
		}
		else if (bEnchantmentListOpen)
		{
			ViewTitle = UCataclysmForgeLayout::EnchantmentListTitle(ShownCard.Name);
			ViewNote = UCataclysmForgeLayout::EnchantmentListNote(ShownEnchantmentChoices.Num(), EnchantmentChoices.Num());
			bViewBack = true;
		}
		else if (ShownTab == ECataclysmCraftTab::Forge && !bAddAffixListOpen)
		{
			ViewTitle = UCataclysmForgeLayout::WholePieceTitle();
		}
		// UNDER THE CARD ON THE FORGE TAB, while no affix is selected, what pressing one does (`7_forge_item.png`).
		if (ShownTab == ECataclysmCraftTab::Forge && SelectedAffix == INDEX_NONE && !Item->Affixes.IsEmpty()
			&& CardNote.IsEmpty())
		{
			CardNote = UCataclysmForgeLayout::SelectAffixCardNote();
		}
		// AND ON THE DISMANTLE TAB, WHAT IT GIVES BACK AND TEACHES (`4_dismantle.png`), from the plan its press uses.
		ShownDismantleLines.Reset();
		if (ShownTab == ECataclysmCraftTab::Dismantle && !ShownDismantleActions.IsEmpty())
		{
			const FCataclysmForgeDismantle DismantlePlan = UCataclysmForgeCraft::DismantlePlanFor(Context(), ChosenTarget);
			if (DismantlePlan.bPossible)
			{
				ShownDismantleLines = UCataclysmForgeLayout::DismantleLinesFor(
					*Item, ShownCard.Name, DismantlePlan, UCataclysmForgeCraft::LearnedAffixTiersFor(Context()),
					UCataclysmForgeCraft::LearnedEnchantmentsFor(Context()),
					UCataclysmDropRoll::LoadPositiveEnchantmentTable(), UCataclysmDropRoll::LoadNegativeEnchantmentTable());
			}
		}
	}
	else
	{
		Detail = Character ? TEXT("Choose a piece to raise.") : TEXT("No character is playing.");
		ShownCard = FCataclysmCraftCard();
		CardNote = Detail;
		UpgradeWords = TEXT("Upgrade");
		ShownSocketActions.Reset();
		ShownSocketWorkActions.Reset();
		ShownAffixActions.Reset();
		ShownEnchantmentActions.Reset();
		OfferedEnchantments.Reset();
		bEnchantmentListOpen = false;
		EnchantmentPicked = NAME_None;
		EnchantmentChoices.Reset();
		ShownEnchantmentChoices.Reset();
		ShownAffixChangeActions.Reset();
		AddableAffixes.Reset();
		ShownDamageTypeActions.Reset();
		ShownBaseActions.Reset();
		ShownOptionActions.Reset();
		ShownDismantleActions.Reset();
		ShownDismantleLines.Reset();
		bAddAffixListOpen = false;
		ShownAddAffixChoices.Reset();
		bDamageTypeListOpen = false;
		DamageTypePicked = NAME_None;
		ShownDamageTypesOpen.Reset();
		ShownKnownTiers.Reset();
		SelectedAffix = INDEX_NONE;
		SelectedSocket = INDEX_NONE;
		ViewTitle.Reset();
		ViewNote.Reset();
		bViewBack = false;
	}

	// THE LEARNED TAB (`5_learned.png`): every affix with its known tier, the item slots they name, and the chosen slot's
	// affixes in the card's place. A slot no longer named, or none chosen yet, gives the first.
	if (ShownTab == ECataclysmCraftTab::Learned)
	{
		ShownLearned = UCataclysmForgeCraft::LearnedAffixesFor(Context());
		ShownSlots = UCataclysmForgeLayout::LearnedSlotsFor(ShownLearned);
		if (!ShownSlots.Contains(ChosenSlot))
		{
			ChosenSlot = ShownSlots.IsEmpty() ? FString() : ShownSlots[0];
		}
		ShownCard = FCataclysmCraftCard();
		ShownCard.Lines = UCataclysmForgeLayout::LearnedAffixLinesFor(ShownLearned, ChosenSlot);
		CardNote.Reset();
		// THE ENCHANTMENTS FOR THE SAME SLOT, at the right (crafting slice 4's list).
		ShownEnchantments = UCataclysmForgeLayout::LearnedEnchantmentsOn(
			UCataclysmForgeCraft::LearnedEnchantmentListFor(Context()), ChosenSlot);
	}

	// DISMANTLING BY RARITY (2026-12-18): what the button under the boxes would take now, on the Dismantle tab only, and
	// why it cannot be pressed -- the rules' refusal, then no rarity ticked, then no piece of one.
	ShownBatch = ShownTab == ECataclysmCraftTab::Dismantle
		? UCataclysmForgeCraft::DismantleBatchFor(Context(), TickedRarities())
		: FCataclysmForgeDismantleBatch();
	DismantleCheckedWords = UCataclysmForgeLayout::DismantleCheckedButtonText(ShownBatch.Num());
	DismantleCheckedRefusal = UCataclysmForgeLayout::DismantleCheckedRefusal(UCataclysmForgeCraft::RefusalNow(Context()),
																			 TickedRarities(), ShownBatch.Num());

	// THE TAB'S ROWS AND THE CONFIRM'S WORDS, from the lists above (crafting slice 1).
	ComposeRows();
	BuildPieceButtons();
	BuildRarityBoxes();
	BuildCard();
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
	TSubclassOf<UCataclysmCraftPiece> PieceWidgetClass = PieceClass.LoadSynchronous();
	TSubclassOf<UCataclysmCraftLine> LineWidgetClass = LineClass.LoadSynchronous();
	if (!PieceWidgetClass || !LineWidgetClass)
	{
		return;
	}
	// ON THE LEARNED TAB, THE ITEM SLOTS, not the pieces: "SHOW AFFIXES FOR", then one row per slot, the chosen one on
	// its ground, as `5_learned.png` draws them.
	if (ShownTab == ECataclysmCraftTab::Learned)
	{
		if (UCataclysmCraftLine* Heading = CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass))
		{
			FCataclysmCraftLine Words;
			Words.Kind = ECataclysmCraftLineKind::Heading;
			Words.Left = UCataclysmForgeLayout::LearnedSlotsHeading();
			Heading->SetLine(Words);
			PieceBox->AddChild(Heading);
			UCataclysmForgeLayout::InsetFromScrollBar(Heading);
		}
		// `ItemSlot`, NOT `Slot`: a widget's own `Slot` member is the panel slot it sits in, and a local of that name
		// hides it (tools/tests/test_no_local_hides_a_class_member.py).
		for (const FString& ItemSlot : ShownSlots)
		{
			if (UCataclysmCraftPiece* Piece = CreateWidget<UCataclysmCraftPiece>(this, PieceWidgetClass))
			{
				FCataclysmForgeEntry Entry;
				Entry.ButtonName = UCataclysmForgeLayout::LearnedSlotButtonNameFor(ItemSlot);
				Entry.Name = ItemSlot;
				Entry.Colour = CataclysmCraftingLook::Ink();
				Piece->SetPiece(Entry, /*bChosen*/ ItemSlot == ChosenSlot);
				Piece->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandlePieceClicked);
				PieceBox->AddChild(Piece);
			}
		}
		return;
	}
	// A HEADING BEFORE WHAT IS WORN AND BEFORE WHAT IS CARRIED, the mocks' "WORN" and "CARRIED" (crafting screen slice
	// 2a). The entries come worn first, then carried (`EntriesFor`), so each heading is written once.
	bool bHeadingWritten[2] = { false, false };
	for (const FCataclysmForgeEntry& Entry : ShownEntries)
	{
		const int32 Group = Entry.Target.bWorn ? 0 : 1;
		if (!bHeadingWritten[Group])
		{
			bHeadingWritten[Group] = true;
			if (UCataclysmCraftLine* Heading = CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass))
			{
				FCataclysmCraftLine Words;
				Words.Kind = ECataclysmCraftLineKind::Heading;
				Words.Left = UCataclysmForgeLayout::PieceHeading(Entry.Target.bWorn);
				Heading->SetLine(Words);
				PieceBox->AddChild(Heading);
				UCataclysmForgeLayout::InsetFromScrollBar(Heading);
			}
		}
		if (UCataclysmCraftPiece* Piece = CreateWidget<UCataclysmCraftPiece>(this, PieceWidgetClass))
		{
			Piece->SetPiece(Entry, /*bChosen*/ bHasChosen && Entry.Target == ChosenTarget);
			Piece->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandlePieceClicked);
			PieceBox->AddChild(Piece);
		}
	}
}

uint8 UCataclysmForgeWidget::TickedRarities() const
{
	// ON THE GAME INSTANCE, so the boxes stand as they were left when the forge opens again, until the game closes.
	const UCataclysmGameInstance* Instance = UCataclysmGameInstance::In(Context());
	return Instance != nullptr ? Instance->ForgeDismantleRarities : LocalTickedRarities;
}

void UCataclysmForgeWidget::KeepTickedRarities(uint8 Ticked)
{
	LocalTickedRarities = Ticked;
	if (UCataclysmGameInstance* Instance = UCataclysmGameInstance::In(Context()))
	{
		Instance->ForgeDismantleRarities = Ticked;
	}
}

void UCataclysmForgeWidget::ChangeRarityBox(int32 Box, bool bTicked)
{
	if (Box < 0 || Box > FCataclysmForgeDismantleBatch::Rarities)
	{
		return;
	}
	// "All rarities" TICKS OR UNTICKS EVERY RARITY; a rarity's box changes that one, and "All rarities" follows from the
	// set (`UCataclysmForgeLayout::AreAllRaritiesTickedIn`).
	KeepTickedRarities(Box == 0 ? UCataclysmForgeLayout::WithAllRaritiesTicked(bTicked)
								: UCataclysmForgeLayout::WithRarityTicked(TickedRarities(),
																		  static_cast<ECataclysmRarity>(Box - 1), bTicked));
	// ANY BOX CHANGED CANCELS THE PRESS WAITING ON THE CONFIRM, as any other press does (ruling h).
	CancelThePendingUpgrade();
	Message.Reset();
	RefreshDisplay();
}

void UCataclysmForgeWidget::HandleRarityBoxChanged(bool bIsChecked)
{
	if (bSyncingRarityBoxes)
	{
		return;
	}
	// THE BOX PRESSED IS THE ONE WHOSE STATE NO LONGER MATCHES THE RARITIES TICKED.
	const uint8 Ticked = TickedRarities();
	for (int32 Box = 0; Box < RarityChecks.Num(); ++Box)
	{
		const UCheckBox* Check = RarityChecks[Box];
		if (Check == nullptr)
		{
			continue;
		}
		const bool bWas = Box == 0 ? UCataclysmForgeLayout::AreAllRaritiesTickedIn(Ticked)
								   : UCataclysmForgeLayout::IsRarityTickedIn(Ticked, static_cast<ECataclysmRarity>(Box - 1));
		if (Check->IsChecked() != bWas && Check->IsChecked() == bIsChecked)
		{
			ChangeRarityBox(Box, bIsChecked);
			return;
		}
	}
}

void UCataclysmForgeWidget::HandleDismantleCheckedClicked()
{
	HandleActionClicked(UCataclysmForgeLayout::DismantleCheckedButtonName());
}

void UCataclysmForgeWidget::BuildRarityBoxes()
{
	namespace Look = CataclysmCraftingLook;
	// ON THE DISMANTLE TAB ONLY, under the carried pieces.
	if (RarityPanel)
	{
		RarityPanel->SetVisibility(ShownTab == ECataclysmCraftTab::Dismantle ? ESlateVisibility::SelfHitTestInvisible
																			  : ESlateVisibility::Collapsed);
	}
	// THE BUTTON, GREYED WITH ITS REASON UNDER IT when it cannot be pressed.
	if (DismantleCheckedLabel)
	{
		DismantleCheckedLabel->SetText(FText::FromString(DismantleCheckedWords));
		// GREYED BY ITS WORDS, NOT ITS FACE, as every crafting button is (`style_button` in the generator).
		DismantleCheckedLabel->SetColorAndOpacity(FSlateColor(DismantleCheckedRefusal.IsEmpty() ? Look::Ink() : Look::Greyed()));
	}
	if (DismantleCheckedReason)
	{
		DismantleCheckedReason->SetText(FText::FromString(DismantleCheckedRefusal));
		DismantleCheckedReason->SetVisibility(DismantleCheckedRefusal.IsEmpty() ? ESlateVisibility::Collapsed
																				: ESlateVisibility::SelfHitTestInvisible);
	}
	if (DismantleCheckedButton)
	{
		DismantleCheckedButton->SetIsEnabled(DismantleCheckedRefusal.IsEmpty());
	}
	if (RarityBoxes == nullptr || WidgetTree == nullptr)
	{
		return;
	}
	// THE BOXES, MADE ONCE: "All rarities", then one per rarity in `ECataclysmRarity`'s order, its words in the colour the
	// screen draws a piece of that rarity's name in (`UCataclysmDropSpawner::ColourFor`, as the piece list's).
	if (RarityChecks.IsEmpty())
	{
		RarityBoxes->ClearChildren();
		const UDataTable* GearRarities = UCataclysmDropRoll::LoadGearRarityTable();
		for (int32 Box = 0; Box <= FCataclysmForgeDismantleBatch::Rarities; ++Box)
		{
			UCheckBox* Check = WidgetTree->ConstructWidget<UCheckBox>(UCheckBox::StaticClass());
			UTextBlock* Words = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			if (Check == nullptr || Words == nullptr)
			{
				continue;
			}
			const ECataclysmRarity Rarity = static_cast<ECataclysmRarity>(FMath::Max(0, Box - 1));
			Words->SetText(FText::FromString(Box == 0 ? UCataclysmForgeLayout::AllRaritiesLabel()
													  : UCataclysmForgeLayout::RarityLabel(Rarity)));
			// THE SCREEN'S OWN FONT, the button's, at the row size.
			if (DismantleCheckedLabel)
			{
				FSlateFontInfo RowFont = DismantleCheckedLabel->GetFont();
				RowFont.Size = Look::Points(Look::RowFontPx);
				Words->SetFont(RowFont);
			}
			Words->SetColorAndOpacity(FSlateColor(Box == 0 ? Look::Ink() : UCataclysmDropSpawner::ColourFor(GearRarities, Rarity)));
			Check->SetContent(Words);
			Check->OnCheckStateChanged.AddDynamic(this, &UCataclysmForgeWidget::HandleRarityBoxChanged);
			if (UVerticalBoxSlot* BoxSlot = Cast<UVerticalBoxSlot>(RarityBoxes->AddChild(Check)))
			{
				BoxSlot->SetPadding(FMargin(0.0f, 0.0f, 0.0f, Look::RowGapPx));
			}
			RarityChecks.Add(Check);
		}
	}
	// TICKED AS THE RARITIES ARE, "All rarities" exactly when every one is.
	TGuardValue<bool> Syncing(bSyncingRarityBoxes, true);
	const uint8 Ticked = TickedRarities();
	for (int32 Box = 0; Box < RarityChecks.Num(); ++Box)
	{
		if (UCheckBox* Check = RarityChecks[Box])
		{
			Check->SetIsChecked(Box == 0 ? UCataclysmForgeLayout::AreAllRaritiesTickedIn(Ticked)
										 : UCataclysmForgeLayout::IsRarityTickedIn(Ticked, static_cast<ECataclysmRarity>(Box - 1)));
		}
	}
}

int32 UCataclysmForgeWidget::RarityBoxesShownForTests() const
{
	return RarityBoxes ? RarityBoxes->GetChildrenCount() : -1;
}

bool UCataclysmForgeWidget::IsDismantleCheckedEnabledForTests() const
{
	return DismantleCheckedButton != nullptr && DismantleCheckedButton->GetIsEnabled();
}

void UCataclysmForgeWidget::BuildCard()
{
	// ON THE LEARNED TAB THE CARD IS A LIST: no frame, no ground, no room inside a frame, and no name or grey line; its
	// only padding is the scrolling list's inset from its bar, on the right, since the card's slot has none (2026-12-18).
	// THE BRUSH IS SWAPPED, NOT TINTED: a transparent tint hid the ground and left the frame's outline drawn, as the first
	// capture of the filled tab showed. The Blueprint's brush and padding are kept to put back on the other tabs.
	const bool bLearned = ShownTab == ECataclysmCraftTab::Learned;
	if (CardFrame)
	{
		if (!bCardFrameKept)
		{
			CardFramePadding = CardFrame->GetPadding();
			CardFrameBrush = CardFrame->Background;
			bCardFrameKept = true;
		}
		CardFrame->SetBrush(bLearned ? FSlateBrush(FSlateNoResource()) : CardFrameBrush);
		CardFrame->SetPadding(bLearned ? FMargin(0.0f, 0.0f, CataclysmCraftingLook::ScrollTextInsetPx, 0.0f)
								: CardFramePadding);
	}
	const ESlateVisibility NameShown = bLearned ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible;
	if (CardName)
	{
		CardName->SetText(FText::FromString(ShownCard.Name));
		CardName->SetColorAndOpacity(FSlateColor(ShownCard.NameColour));
		CardName->SetVisibility(NameShown);
	}
	if (CardSub)
	{
		CardSub->SetText(FText::FromString(ShownCard.Sub));
		CardSub->SetVisibility(NameShown);
	}
	if (CardLines == nullptr)
	{
		return;
	}
	CardLines->ClearChildren();
	TSubclassOf<UCataclysmCraftLine> LineWidgetClass = LineClass.LoadSynchronous();
	if (!LineWidgetClass)
	{
		return;
	}
	// AN AFFIX ON THE FORGE TAB AND A SOCKET ON THE JEWELER TAB ARE PRESSABLE, with an arrow, the one selected outlined
	// (the owner, 2026-12-18); every other line is a plain `WBP_CraftLine`, as is every line when the row asset is absent.
	TSubclassOf<UCataclysmCraftCardRow> CardRowWidgetClass = CardRowClass.LoadSynchronous();
	for (const FCataclysmCraftLine& Each : ShownCard.Lines)
	{
		const FName Pressed = UCataclysmForgeLayout::CardButtonNameFor(Each, ShownTab);
		if (!Pressed.IsNone() && CardRowWidgetClass)
		{
			if (UCataclysmCraftCardRow* Row = CreateWidget<UCataclysmCraftCardRow>(this, CardRowWidgetClass))
			{
				const bool bPicked = (Each.AffixIndex != INDEX_NONE && Each.AffixIndex == SelectedAffix)
					|| (Each.SocketIndex != INDEX_NONE && Each.SocketIndex == SelectedSocket);
				Row->SetCardLine(Each, Pressed, bPicked);
				Row->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandleCardRowClicked);
				CardLines->AddChild(Row);
				continue;
			}
		}
		if (UCataclysmCraftLine* Line = CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass))
		{
			Line->SetLine(Each);
			CardLines->AddChild(Line);
		}
	}
}

void UCataclysmForgeWidget::SayTheBasesRefusalOnce(int32 First, int32& Reasons)
{
	// EVERY BASE COSTS THE SAME, so what refuses one refuses all: too little gold, the forge's rules or an option.
	FString Shared;
	for (int32 Index = First; Index < ShownRows.Num(); ++Index)
	{
		const FCataclysmForgeRowCost& Cost = ShownRows[Index].Cost;
		if (!Cost.bCosted)
		{
			continue;
		}
		if (Cost.Refusal.IsEmpty() || (!Shared.IsEmpty() && Cost.Refusal != Shared))
		{
			return;
		}
		Shared = Cost.Refusal;
	}
	if (Shared.IsEmpty())
	{
		return;
	}
	for (int32 Index = First; Index < ShownRows.Num(); ++Index)
	{
		ShownRows[Index].Cost.Refusal.Reset();
	}
	FCataclysmCraftRow Why;
	Why.ButtonName = UCataclysmForgeLayout::UnavailableButtonNameFor(Reasons++);
	Why.Label = Shared;
	Why.Family = ECataclysmCraftFamily::Base;
	Why.bAvailable = false;
	ShownRows.Insert(Why, First);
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
		// WHAT IT COSTS, from the quote its first press uses (crafting screen slice 2b).
		Row.Cost = RowCostFor(ButtonName);
		ShownRows.Add(Row);
	};

	// THE ADD-AN-AFFIX LIST IN PLACE OF THE FORGE TAB'S ROWS while it is open (2026-12-18, the owner's request): its
	// heading, Back, then each affix the piece's slot can take, a learned and addable one choosable and the rest greyed,
	// each with its note; the one chosen on the chosen ground.
	if (bAddAffixListOpen)
	{
		FCataclysmCraftRow Heading;
		Heading.Label = UCataclysmForgeLayout::AddAffixListHeading(ShownCard.Name);
		Heading.Family = ECataclysmCraftFamily::Affixes;
		Heading.bHeading = true;
		Heading.bAvailable = false;
		ShownRows.Add(Heading);
		FCataclysmCraftRow Back;
		Back.ButtonName = UCataclysmForgeLayout::AddAffixBackButtonName();
		Back.Label = TEXT("Back");
		Back.Family = ECataclysmCraftFamily::Affixes;
		ShownRows.Add(Back);
		for (const FCataclysmAddAffixChoice& Choice : ShownAddAffixChoices)
		{
			FCataclysmCraftRow Row;
			Row.ButtonName = UCataclysmForgeLayout::AddAffixChoiceButtonNameFor(Choice.Affix);
			Row.Label = Choice.Name;
			Row.Family = ECataclysmCraftFamily::Affixes;
			Row.Note = Choice.Note;
			Row.bGreyed = !Choice.bChoosable;
			Row.bChosen = Choice.Affix == AddAffixPicked;
			ShownRows.Add(Row);
		}
	}

	// THE ENCHANTER'S DAMAGE-TYPE LIST IN PLACE OF ITS ROWS while it is open (the owner, 2026-12-18), as the add-an-affix
	// list: its heading, Back, then each type the weapon can be given, the one chosen on the chosen ground.
	if (bDamageTypeListOpen)
	{
		FCataclysmCraftRow Heading;
		Heading.Label = UCataclysmForgeLayout::DamageTypeListHeading(ShownCard.Name);
		Heading.Family = ECataclysmCraftFamily::DamageTypes;
		Heading.bHeading = true;
		Heading.bAvailable = false;
		ShownRows.Add(Heading);
		FCataclysmCraftRow Back;
		Back.ButtonName = UCataclysmForgeLayout::DamageTypeListBackButtonName();
		Back.Label = TEXT("Back");
		Back.Family = ECataclysmCraftFamily::DamageTypes;
		ShownRows.Add(Back);
		for (const FName& Type : ShownDamageTypesOpen)
		{
			FCataclysmCraftRow Row;
			Row.ButtonName = UCataclysmForgeLayout::DamageTypeChoiceButtonNameFor(Type);
			Row.Label = Type.ToString();
			Row.Family = ECataclysmCraftFamily::DamageTypes;
			Row.bChosen = Type == DamageTypePicked;
			ShownRows.Add(Row);
		}
	}

	if (bEnchantmentListOpen)
	{
		ComposeEnchantmentListRows();
	}

	// A SELECTED AFFIX OR SOCKET IN PLACE OF THE TAB'S FAMILIES (the owner, 2026-12-18): only that part's actions.
	const bool bAffixView = ShownTab == ECataclysmCraftTab::Forge && SelectedAffix != INDEX_NONE;
	const bool bSocketView = ShownTab == ECataclysmCraftTab::Jeweler && SelectedSocket != INDEX_NONE;
	if (bAffixView)
	{
		ComposeAffixViewRows();
	}
	else if (bSocketView)
	{
		ComposeSocketViewRows();
	}
	const bool bFamilies =
		!bAddAffixListOpen && !bDamageTypeListOpen && !bEnchantmentListOpen && !bAffixView && !bSocketView;

	// EACH FAMILY ON THE TAB: its heading, then its actions in the order the screen offered them before tabs, or the
	// reason it offers none, greyed (the coordinating session, 2026-12-17: never an empty column).
	for (const ECataclysmCraftFamily Family : bFamilies ? UCataclysmForgeLayout::FamiliesOn(ShownTab)
														 : TArray<ECataclysmCraftFamily>())
	{
		FCataclysmCraftRow Heading;
		Heading.Label = UCataclysmForgeLayout::FamilyHeading(Family);
		Heading.Family = Family;
		Heading.bHeading = true;
		Heading.bAvailable = false;
		// THE LEARNED TAB'S HEADING CARRIES ITS COUNT for the chosen slot, as the mock's "(3 OF 41)" does.
		if (Family == ECataclysmCraftFamily::Learned && !ShownEnchantments.IsEmpty())
		{
			const int32 Learned = static_cast<int32>(
				Algo::CountIf(ShownEnchantments, [](const FCataclysmLearnedEnchantment& Each) { return Each.bLearned; }));
			Heading.Label = UCataclysmForgeLayout::LearnedEnchantmentsHeading(Learned, ShownEnchantments.Num());
		}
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
			// THE OPENING VIEW ACTS ON THE WHOLE PIECE (`7_forge_item.png`): only the add row. An affix's reroll, perfect,
			// raise and shift are its own view's, opened by pressing it on the card (the owner, 2026-12-18).
			for (const FCataclysmForgeAffixChangeAction& Action : ShownAffixChangeActions)
			{
				if (!Action.bShift)
				{
					AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
				}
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
		case ECataclysmCraftFamily::Base:
			// EVERY BASE OF THE PIECE'S KIND AT ONCE (the owner, 2026-12-30): the one it has as a line of words, then each
			// other as a row with its price, and under it its built-in stats at this piece's level beside today's. A piece
			// with no other base to become shows the family's reason instead.
			if (ShownBaseActions.Num() < 2)
			{
				break;
			}
			for (const FCataclysmForgeBaseAction& Action : ShownBaseActions)
			{
				if (!Action.bToday)
				{
					AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
				}
				FCataclysmCraftRow Stats;
				Stats.ButtonName = UCataclysmForgeLayout::UnavailableButtonNameFor(Reasons++);
				Stats.Label = Action.bToday ? UCataclysmForgeLayout::BaseTodayLine(Action) : Action.Stats;
				Stats.Family = Family;
				Stats.bAvailable = false;
				Stats.bDetail = true;
				Stats.bInInk = Action.bToday;
				if (!Stats.Label.IsEmpty())
				{
					ShownRows.Add(Stats);
				}
			}
			SayTheBasesRefusalOnce(Before, Reasons);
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
			// THE OPENING VIEW ADDS A SOCKET ONLY; a socket's gems, its unsocket and its type are its own view's, opened
			// by pressing it on the card (the owner, 2026-12-18; `9_jeweler_socket.png`).
			for (const FCataclysmForgeSocketWorkAction& Action : ShownSocketWorkActions)
			{
				if (Action.bAdd)
				{
					AddRow(Family, Action.ButtonName, Action.Label, Action.ButtonName == PendingSocketAction);
				}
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
		case ECataclysmCraftFamily::Learned:
		{
			// EACH ENCHANTMENT LEARNED, listed in the table's order; THEN ONE GREYED LINE for the rest, as the mock draws
			// them, rather than some five hundred greyed rows.
			int32 NotLearned = 0;
			for (const FCataclysmLearnedEnchantment& Each : ShownEnchantments)
			{
				if (!Each.bLearned)
				{
					++NotLearned;
					continue;
				}
				FCataclysmCraftRow Line;
				Line.Label = Each.Text;
				Line.Family = Family;
				Line.bAvailable = false;
				Line.bListed = true;
				ShownRows.Add(Line);
			}
			if (NotLearned > 0)
			{
				FCataclysmCraftRow Rest;
				Rest.Label = UCataclysmForgeLayout::UnlearnedEnchantmentsLine(NotLearned);
				Rest.Family = Family;
				Rest.bAvailable = false;
				ShownRows.Add(Rest);
			}
			break;
		}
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
		// THE HINT THAT A PART OF THE CARD CAN BE PRESSED, after the family it stands in for: the affixes' on the Forge
		// tab (`7_forge_item.png` writes it at the foot; here it follows the base, the last family), the sockets' on
		// the Jeweler tab.
		const bool bAffixHint = Family == ECataclysmCraftFamily::Base && ShownTab == ECataclysmCraftTab::Forge
			&& ShownCard.Lines.ContainsByPredicate([](const FCataclysmCraftLine& Line) { return Line.AffixIndex != INDEX_NONE; });
		const bool bSocketHint = Family == ECataclysmCraftFamily::Sockets
			&& ShownCard.Lines.ContainsByPredicate([](const FCataclysmCraftLine& Line) { return Line.SocketIndex != INDEX_NONE; });
		if (bAffixHint || bSocketHint)
		{
			FCataclysmCraftRow Hint;
			Hint.ButtonName = UCataclysmForgeLayout::UnavailableButtonNameFor(Reasons++);
			Hint.Label = bAffixHint ? UCataclysmForgeLayout::SelectAffixHint() : UCataclysmForgeLayout::SelectSocketHint();
			Hint.Family = Family;
			Hint.bAvailable = false;
			ShownRows.Add(Hint);
		}
	}
	// THE JEWELER'S AND THE ENCHANTER'S CRAFTS ADD RESIDUE TOO, so their opening views end with the same options the
	// Forge's Residue family holds (the coordinating session's ruling, 2026-12-18).
	if (bFamilies && bHasChosen
		&& (ShownTab == ECataclysmCraftTab::Jeweler || ShownTab == ECataclysmCraftTab::Enchanter))
	{
		AddResidueOptionRows();
	}

	// THE CONFIRM'S WORDS: the action waiting on it, by the label its row shows, and what it will charge. ON THE
	// DISMANTLE TAB, "Dismantle" before its first press, as `4_dismantle.png` draws it (2026-12-18).
	ConfirmWords = UCataclysmForgeLayout::ConfirmIdleText;
	const bool bDismantleOffered = ShownTab == ECataclysmCraftTab::Dismantle && !ShownDismantleLines.IsEmpty();
	if (bDismantleOffered && !IsConfirmWaiting())
	{
		ConfirmWords = UCataclysmForgeLayout::DismantleConfirmText(/*bWaiting*/ false);
	}
	if (!IsConfirmWaiting())
	{
		ComposePreview(FString());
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
	// A BASE'S ROW READS ITS NAME ALONE, so the confirm says what the press does: "Change to Hood".
	FCataclysmForgeBaseAction PendingBase;
	const bool bBasePending = UCataclysmForgeLayout::BaseActionForButton(PendingSocketAction, ShownBaseActions, PendingBase);
	if (bBasePending)
	{
		Consider(PendingBase.ButtonName, TEXT("Change to ") + PendingBase.Label);
	}
	ConfirmWords = UCataclysmForgeLayout::ConfirmButtonText(Action.IsEmpty() ? FString(TEXT("Confirm")) : Action,
															PendingGold, PendingDays);
	// THE ADD ROW'S CONFIRM IS "Add affix", its row's words being the list's (2026-12-18); THE DISMANTLE'S ASKS FOR THE
	// SECOND PRESS, as its first press's question did.
	if (PendingSocketAction == UCataclysmForgeLayout::AddAffixButtonName())
	{
		ConfirmWords = UCataclysmForgeLayout::ConfirmButtonText(TEXT("Add affix"), PendingGold, PendingDays);
	}
	// THE DAMAGE-TYPE CHOOSER'S CONFIRM AND PREVIEW NAME THE TYPE CHOSEN, its row's words being the list's (the owner,
	// 2026-12-18): "Infuse Death" on the confirm, "Infuse | Death" in the foot.
	else if (PendingSocketAction == UCataclysmForgeLayout::InfuseChosenTypeButtonName() && !DamageTypePicked.IsNone())
	{
		Action = FString::Printf(TEXT("Infuse: %s"), *DamageTypePicked.ToString());
		ConfirmWords = UCataclysmForgeLayout::ConfirmButtonText(TEXT("Infuse ") + DamageTypePicked.ToString(), PendingGold,
																PendingDays);
	}
	// AND THE CHOSEN ENCHANTMENT'S: the sentence and its drawback in the foot, one word on the button, since a sentence is
	// longer than a button (2026-12-30).
	else if (PendingSocketAction == UCataclysmForgeLayout::ChosenEnchantmentButtonName() && !EnchantmentPicked.IsNone())
	{
		Action = UCataclysmForgeLayout::ChosenEnchantmentPreview(
			EnchantmentPicked, UCataclysmDropRoll::LoadPositiveEnchantmentTable(),
			UCataclysmDropRoll::LoadNegativeEnchantmentTable());
		ConfirmWords = UCataclysmForgeLayout::ConfirmButtonText(TEXT("Imprint"), PendingGold, PendingDays);
	}
	else if (PendingSocketAction == UCataclysmForgeLayout::DismantleButtonName())
	{
		ConfirmWords = UCataclysmForgeLayout::DismantleConfirmText(/*bWaiting*/ true);
	}
	// DISMANTLING BY RARITY'S CONFIRM NAMES HOW MANY PIECES GO, "Dismantle 10 pieces" (2026-12-18).
	else if (PendingSocketAction == UCataclysmForgeLayout::DismantleCheckedButtonName())
	{
		ConfirmWords = UCataclysmForgeLayout::DismantleCheckedConfirmText(ShownBatch.Num());
	}
	// AND A BASE'S FOOT NAMES THE CRAFT AND THE BASE CHOSEN, "Change base | Hood" (2026-12-30).
	else if (bBasePending)
	{
		Action = TEXT("Change base: ") + PendingBase.Label;
	}
	ComposePreview(Action);
}

void UCataclysmForgeWidget::ComposePreview(const FString& Action)
{
	ShownPreview.Reset();
	PreviewWarning.Reset();
	if (ShownTab == ECataclysmCraftTab::Learned)
	{
		return;
	}
	// DISMANTLING BY RARITY, WAITING ON ITS CONFIRM: each ticked rarity's pieces and the total, what they give and what
	// they teach (2026-12-18). Before the chosen piece's lines, which it replaces until it is done or cancelled.
	if (PendingSocketAction == UCataclysmForgeLayout::DismantleCheckedButtonName())
	{
		ShownPreview = UCataclysmForgeLayout::DismantleCheckedPreviewFor(ShownBatch);
		return;
	}
	// THE DISMANTLE TAB'S TWO LINES, before its press and after it (`4_dismantle.png`).
	if (ShownTab == ECataclysmCraftTab::Dismantle && !ShownDismantleLines.IsEmpty())
	{
		ShownPreview = UCataclysmForgeLayout::DismantlePreviewFor(ShownCard.Name);
		return;
	}
	// THE ACTION WAITING ON ITS CONFIRM, from the same quote its row and its press read; NOT WHILE THE THRESHOLD QUESTION
	// IS ASKED, whose words the message carries.
	if (!IsConfirmWaiting() || bThresholdAsked || Action.IsEmpty())
	{
		return;
	}
	const FName Pending = bUpgradeAsked ? UCataclysmForgeLayout::UpgradeButtonName() : PendingSocketAction;
	const FCataclysmForgeRowCost Cost = RowCostFor(Pending);
	ShownPreview = UCataclysmForgeLayout::CraftPreviewFor(Action, Cost);
	// AND WHAT ITS DAYS WILL BRING (`.warn`), the words its first press ends with (#2857).
	PreviewWarning = TimersRunningOutIn(Cost.Days).TrimStartAndEnd();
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

	// THE TABS, one `WBP_CraftTab` each, the tab shown underlined.
	TSubclassOf<UCataclysmCraftTab> TabWidgetClass = TabClass.LoadSynchronous();
	if (TabRow != nullptr && TabWidgetClass)
	{
		TabRow->ClearChildren();
		for (const ECataclysmCraftTab Each : UCataclysmForgeLayout::CraftTabs())
		{
			if (UCataclysmCraftTab* TabButton = CreateWidget<UCataclysmCraftTab>(this, TabWidgetClass))
			{
				TabButton->SetChoice(UCataclysmForgeLayout::TabButtonNameFor(Each),
									 FText::FromString(UCataclysmForgeLayout::TabName(Each)),
									 /*bChosen*/ Each == ShownTab, /*bAvailable*/ true);
				TabButton->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandleTabClicked);
				TabRow->AddChild(TabButton);
			}
		}
	}

	// THE COLUMNS' WIDTHS FOR THE TAB (the owner, 2026-12-18), with the tabs, before the rows.
	SetColumnWidths();
	BuildEnchantmentFinder();

	if (ActionBox == nullptr)
	{
		return;
	}
	ActionBox->ClearChildren();
	// AN ACTION IS A `WBP_CraftActionRow` with its cost (crafting screen slice 2b); the plain choice button is kept for a
	// screen made without the generated assets.
	TSubclassOf<UCataclysmCraftActionRow> RowClass = ActionRowClass.LoadSynchronous();
	if (!ButtonClass && !RowClass)
	{
		return;
	}

	// THE COLUMN HEADER, ACTION / MATERIAL (HELD) / GOLD / DAYS, over a tab that offers any action, as the mocks draw it;
	// NOT OVER THE DISMANTLE TAB'S VIEW OR THE ADD-AN-AFFIX LIST, which have no cost columns (2026-12-18).
	const bool bDismantleView = ShownTab == ECataclysmCraftTab::Dismantle && !ShownDismantleLines.IsEmpty();
	if (ActionHeader)
	{
		const bool bAnyAction = ShownRows.ContainsByPredicate([](const FCataclysmCraftRow& Row)
															  { return !Row.bHeading && Row.bAvailable && !Row.bListed; });
		ActionHeader->SetVisibility(bAnyAction && !bDismantleView && !bAddAffixListOpen && !bDamageTypeListOpen
										&& !bEnchantmentListOpen
										? ESlateVisibility::HitTestInvisible
										: ESlateVisibility::Collapsed);
	}

	// THE DISMANTLE TAB'S VIEW IN PLACE OF ITS ROWS (`4_dismantle.png`): a `WBP_CraftLine` per line, headings with the gap
	// above them. Its one action, the dismantle, is the confirm button's (`HandleConfirmClicked`).
	TSubclassOf<UCataclysmCraftLine> ViewLineClass = LineClass.LoadSynchronous();
	if (bDismantleView && ViewLineClass)
	{
		for (const FCataclysmCraftLine& Each : ShownDismantleLines)
		{
			if (UCataclysmCraftLine* Line = CreateWidget<UCataclysmCraftLine>(this, ViewLineClass))
			{
				Line->SetLine(Each);
				UPanelSlot* Placed = ActionBox->AddChild(Line);
				if (UVerticalBoxSlot* LineSlot = Cast<UVerticalBoxSlot>(Placed))
				{
					LineSlot->SetHorizontalAlignment(HAlign_Fill);
					LineSlot->SetPadding(FMargin(0.0f, Each.Kind == ECataclysmCraftLineKind::Heading ? Look::HeadingGapPx : 0.0f,
												 Look::ScrollTextInsetPx, 0.0f));
				}
			}
		}
		return;
	}

	// THE TAB'S ROWS: a heading or a reason as text, greyed for a reason; an action as a row with its cost; the Learned
	// tab's enchantments as `WBP_CraftLine`s, each at the row size with its rule under it as `5_learned.png` draws them,
	// a learned one in the enchantment colour and the line for the rest greyed.
	TSubclassOf<UCataclysmCraftLine> LineWidgetClass = LineClass.LoadSynchronous();
	for (const FCataclysmCraftRow& Row : ShownRows)
	{
		UWidget* Made = nullptr;
		bool bLine = false;
		if (Row.Family == ECataclysmCraftFamily::Learned && !Row.bHeading && LineWidgetClass)
		{
			if (UCataclysmCraftLine* Line = CreateWidget<UCataclysmCraftLine>(this, LineWidgetClass))
			{
				FCataclysmCraftLine Words;
				Words.Left = Row.Label;
				Words.Kind = Row.bListed ? ECataclysmCraftLineKind::Enchantment : ECataclysmCraftLineKind::Unlearned;
				Line->SetLine(Words);
				Made = Line;
				bLine = true;
			}
		}
		else if (Row.bHeading || !Row.bAvailable)
		{
			if (WidgetTree == nullptr)
			{
				continue;
			}
			UTextBlock* Text = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
			Text->SetText(FText::FromString(Row.Label));
			Text->SetFontSize(Look::Points(Row.bHeading ? Look::HeadingFontPx
										  : Row.bListed ? Look::RowFontPx
										  : Row.bInInk ? Look::NoteFontPx
										  : Look::ReasonFontPx));
			if (Row.bDetail && DetailLabel)
			{
				// THE SCREEN'S REGULAR FACE, as an action row's reason line has it: a text block made here is bold.
				FSlateFontInfo Quiet = DetailLabel->GetFont();
				Quiet.Size = Text->GetFont().Size;
				Text->SetFont(Quiet);
			}
			Text->SetColorAndOpacity(FSlateColor(Row.bHeading ? Look::Heading()
												 : Row.bListed ? Look::Enchantment()
												 : Row.bInInk ? Look::Ink()
												 : Look::Greyed()));
			Text->SetAutoWrapText(true);
			Made = Text;
		}
		else if (UCataclysmCraftActionRow* ActionRow = RowClass ? CreateWidget<UCataclysmCraftActionRow>(this, RowClass)
																	: nullptr)
		{
			ActionRow->SetRow(Row);
			ActionRow->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandleActionClicked);
			Made = ActionRow;
		}
		else if (UCataclysmChoiceButton* Button = ButtonClass ? CreateWidget<UCataclysmChoiceButton>(this, ButtonClass)
															 : nullptr)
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
			// THE INSET FROM THE SCROLL BAR ON EVERY ROW BUT AN ACTION ROW, which keeps it inside its ground (2026-12-18).
			const float RightPx = Made->IsA<UCataclysmCraftActionRow>() ? 0.0f : Look::ScrollTextInsetPx;
			RowSlot->SetPadding(
				FMargin(Row.bDetail ? Look::ActionPaddingXPx : 0.0f, Row.bHeading ? Look::HeadingGapPx : 0.0f, RightPx,
						bLine ? 0.0f : Look::RowGapPx));
		}
	}
}

void UCataclysmForgeWidget::MakeEnchantmentFinder()
{
	namespace Look = CataclysmCraftingLook;
	UPanelWidget* Column = ViewHead ? ViewHead->GetParent() : nullptr;
	if (EnchantmentFinder || !WidgetTree || !Column)
	{
		return;
	}
	EnchantmentFinder = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	EnchantmentSearchBox = WidgetTree->ConstructWidget<UEditableTextBox>(UEditableTextBox::StaticClass());
	EnchantmentFilterRow = WidgetTree->ConstructWidget<UHorizontalBox>(UHorizontalBox::StaticClass());

	// THE SCREEN'S OWN PANEL, EDGE, INK AND FONT, square-cornered as its frames are; the edge is lighter while typing.
	const auto Framed = [](const FLinearColor& Edge)
	{ return FSlateRoundedBoxBrush(FSlateColor(Look::Panel()), 0.0f, FSlateColor(Edge), 1.0f); };
	FEditableTextBoxStyle Style = EnchantmentSearchBox->GetWidgetStyle();
	Style.SetBackgroundImageNormal(Framed(Look::Edge()));
	Style.SetBackgroundImageHovered(Framed(Look::Grey()));
	Style.SetBackgroundImageFocused(Framed(Look::Gold()));
	Style.SetBackgroundImageReadOnly(Framed(Look::Edge()));
	Style.SetBackgroundColor(FSlateColor(FLinearColor::White));
	Style.SetForegroundColor(FSlateColor(Look::Ink()));
	Style.SetFocusedForegroundColor(FSlateColor(Look::Ink()));
	Style.SetPadding(FMargin(Look::ActionPaddingXPx, Look::LinePaddingPx));
	if (DismantleCheckedLabel)
	{
		FSlateFontInfo RowFont = DismantleCheckedLabel->GetFont();
		RowFont.Size = Look::Points(Look::RowFontPx);
		Style.SetFont(RowFont);
	}
	EnchantmentSearchBox->SetWidgetStyle(Style);
	// ENTER LEAVES THE BOX TYPED INTO. By the engine's default it takes the keyboard from everything until a click.
	EnchantmentSearchBox->SetClearKeyboardFocusOnCommit(false);
	EnchantmentSearchBox->SetHintText(FText::FromString(UCataclysmForgeLayout::EnchantmentSearchHint()));
	EnchantmentSearchBox->OnTextChanged.AddDynamic(this, &UCataclysmForgeWidget::HandleEnchantmentSearchChanged);

	EnchantmentFinder->AddChild(EnchantmentSearchBox);
	if (UVerticalBoxSlot* FilterSlot = Cast<UVerticalBoxSlot>(EnchantmentFinder->AddChild(EnchantmentFilterRow)))
	{
		FilterSlot->SetPadding(FMargin(0.0f, Look::RowGapPx, 0.0f, 0.0f));
	}
	if (UVerticalBoxSlot* FinderSlot =
			Cast<UVerticalBoxSlot>(Column->InsertChildAt(Column->GetChildIndex(ViewHead) + 1, EnchantmentFinder)))
	{
		FinderSlot->SetHorizontalAlignment(HAlign_Fill);
		FinderSlot->SetPadding(FMargin(Look::ActionPaddingXPx, 0.0f, Look::ActionPaddingXPx + Look::ScrollTextInsetPx,
									   Look::HeadingGapPx));
	}
	EnchantmentFinder->SetVisibility(ESlateVisibility::Collapsed);
}

void UCataclysmForgeWidget::BuildEnchantmentFinder()
{
	if (!EnchantmentFinder || !EnchantmentFilterRow)
	{
		return;
	}
	EnchantmentFinder->SetVisibility(bEnchantmentListOpen ? ESlateVisibility::SelfHitTestInvisible
														   : ESlateVisibility::Collapsed);
	EnchantmentFilterRow->ClearChildren();
	TSubclassOf<UCataclysmCraftTab> TabWidgetClass = TabClass.LoadSynchronous();
	if (!bEnchantmentListOpen || !TabWidgetClass)
	{
		return;
	}
	for (const ECataclysmEnchantmentFilter Each : UCataclysmForgeLayout::EnchantmentFiltersFor(EnchantmentChoices))
	{
		if (UCataclysmCraftTab* FilterTab = CreateWidget<UCataclysmCraftTab>(this, TabWidgetClass))
		{
			FilterTab->SetChoice(UCataclysmForgeLayout::EnchantmentFilterButtonNameFor(Each),
								 FText::FromString(UCataclysmForgeLayout::EnchantmentFilterName(Each)),
								 /*bChosen*/ Each == EnchantmentFilter, /*bAvailable*/ true);
			FilterTab->OnChoiceClicked.AddDynamic(this, &UCataclysmForgeWidget::HandleActionClicked);
			EnchantmentFilterRow->AddChild(FilterTab);
		}
	}
}

bool UCataclysmForgeWidget::IsEnchantmentFinderShownForTests() const
{
	return EnchantmentFinder && EnchantmentFinder->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmForgeWidget::NarrowEnchantments()
{
	// A FILTER THAT NO LONGER HAS A BUTTON IS NOT LEFT ON: it would hide rows with nothing on the screen saying so.
	if (!UCataclysmForgeLayout::EnchantmentFiltersFor(EnchantmentChoices).Contains(EnchantmentFilter))
	{
		EnchantmentFilter = ECataclysmEnchantmentFilter::All;
	}
	ShownEnchantmentChoices =
		UCataclysmForgeLayout::EnchantmentChoicesMatching(EnchantmentChoices, EnchantmentFilter, EnchantmentSearch);
}

void UCataclysmForgeWidget::HandleEnchantmentSearchChanged(const FText& Typed)
{
	const FString Words = Typed.ToString();
	if (!bEnchantmentListOpen || Words == EnchantmentSearch)
	{
		return;
	}
	EnchantmentSearch = Words;
	EnchantmentRowsShown = UCataclysmForgeLayout::EnchantmentRowsAtOnce;
	NarrowEnchantments();
	ViewNote = UCataclysmForgeLayout::EnchantmentListNote(ShownEnchantmentChoices.Num(), EnchantmentChoices.Num());
	ComposeRows();
	BuildActionButtons();
	WriteLines();
}

void UCataclysmForgeWidget::ComposeEnchantmentListRows()
{
	const int32 Shown = FMath::Min(EnchantmentRowsShown, ShownEnchantmentChoices.Num());
	for (int32 Index = 0; Index < Shown; ++Index)
	{
		const FCataclysmEnchantmentChoice& Choice = ShownEnchantmentChoices[Index];
		FCataclysmCraftRow Row;
		Row.ButtonName = UCataclysmForgeLayout::EnchantmentChoiceButtonNameFor(Choice.Positive);
		Row.Label = Choice.Text;
		Row.Family = ECataclysmCraftFamily::Enchantments;
		Row.Note = Choice.Note;
		Row.bAcrossTheColumns = true;
		Row.bChosen = Choice.Positive == EnchantmentPicked;
		ShownRows.Add(Row);
	}
	if (ShownEnchantmentChoices.IsEmpty())
	{
		FCataclysmCraftRow Nothing;
		Nothing.ButtonName = UCataclysmForgeLayout::UnavailableButtonNameFor(0);
		Nothing.Label = UCataclysmForgeLayout::EnchantmentListNothingText();
		Nothing.Family = ECataclysmCraftFamily::Enchantments;
		Nothing.bAvailable = false;
		ShownRows.Add(Nothing);
	}
	else if (Shown < ShownEnchantmentChoices.Num())
	{
		FCataclysmCraftRow More;
		More.ButtonName = UCataclysmForgeLayout::EnchantmentShowMoreButtonName();
		More.Label = UCataclysmForgeLayout::EnchantmentShowMoreText(ShownEnchantmentChoices.Num() - Shown);
		More.Family = ECataclysmCraftFamily::Enchantments;
		ShownRows.Add(More);
	}
}

void UCataclysmForgeWidget::SetColumnWidths()
{
	if (CardColumn)
	{
		CardColumn->SetWidthOverride(UCataclysmForgeLayout::CardColumnWidthFor(ShownTab));
	}
	if (ActionsColumnBox)
	{
		// A WIDTH OF ITS OWN ON THE LEARNED TAB, in an automatic slot so the width holds; FILLING THE REST ELSEWHERE, where a
		// width in a filling slot would be ignored anyway.
		const float Width = UCataclysmForgeLayout::ActionsColumnWidthFor(ShownTab);
		if (Width > 0.0f)
		{
			ActionsColumnBox->SetWidthOverride(Width);
		}
		else
		{
			ActionsColumnBox->ClearWidthOverride();
		}
		if (UHorizontalBoxSlot* ColumnSlot = Cast<UHorizontalBoxSlot>(ActionsColumnBox->Slot))
		{
			ColumnSlot->SetSize(FSlateChildSize(Width > 0.0f ? ESlateSizeRule::Automatic : ESlateSizeRule::Fill));
		}
	}
}

float UCataclysmForgeWidget::CardColumnWidthForTests() const
{
	return CardColumn ? CardColumn->GetWidthOverride() : -1.0f;
}

float UCataclysmForgeWidget::ActionsColumnWidthForTests() const
{
	if (ActionsColumnBox == nullptr)
	{
		return -1.0f;
	}
	const UHorizontalBoxSlot* ColumnSlot = Cast<UHorizontalBoxSlot>(ActionsColumnBox->Slot);
	const bool bFills = ColumnSlot != nullptr && ColumnSlot->GetSize().SizeRule == ESlateSizeRule::Fill;
	return bFills ? 0.0f : ActionsColumnBox->GetWidthOverride();
}

void UCataclysmForgeWidget::DrawPreview()
{
	UWidget* Rows[3] = {PreviewRow1, PreviewRow2, PreviewRow3};
	UTextBlock* Keys[3] = {PreviewKey1, PreviewKey2, PreviewKey3};
	UTextBlock* Values[3] = {PreviewValue1, PreviewValue2, PreviewValue3};
	for (int32 Index = 0; Index < 3; ++Index)
	{
		const bool bUsed = ShownPreview.IsValidIndex(Index);
		if (Rows[Index])
		{
			Rows[Index]->SetVisibility(bUsed ? ESlateVisibility::SelfHitTestInvisible : ESlateVisibility::Collapsed);
		}
		if (Keys[Index])
		{
			Keys[Index]->SetText(FText::FromString(bUsed ? ShownPreview[Index].Key : FString()));
		}
		if (Values[Index])
		{
			Values[Index]->SetText(FText::FromString(bUsed ? ShownPreview[Index].Value : FString()));
		}
	}
	if (PreviewWarn)
	{
		PreviewWarn->SetText(FText::FromString(PreviewWarning));
		PreviewWarn->SetVisibility(PreviewWarning.IsEmpty() ? ESlateVisibility::Collapsed
															: ESlateVisibility::SelfHitTestInvisible);
	}
}

int32 UCataclysmForgeWidget::PreviewRowsShownForTests() const
{
	const UWidget* Rows[3] = {PreviewRow1, PreviewRow2, PreviewRow3};
	if (Rows[0] == nullptr)
	{
		return -1;
	}
	int32 Shown = 0;
	for (const UWidget* Row : Rows)
	{
		Shown += Row != nullptr && Row->GetVisibility() != ESlateVisibility::Collapsed ? 1 : 0;
	}
	return Shown;
}

bool UCataclysmForgeWidget::IsConfirmPressable() const
{
	return IsConfirmWaiting() || (ShownTab == ECataclysmCraftTab::Dismantle && !ShownDismantleLines.IsEmpty());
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
	bAddAffixListOpen = false;
	// AND A SELECTED PART AND THE DAMAGE-TYPE LIST: a tab opens on its opening view (the owner, 2026-12-18).
	bDamageTypeListOpen = false;
	bEnchantmentListOpen = false;
	ClearSelection();
	ShownTab = Next;
	RefreshDisplay();
}

void UCataclysmForgeWidget::HandleConfirmClicked()
{
	// THE ADD ROW'S PRESS FROM HERE DOES THE CRAFT, rather than open the list as a press of the row does (2026-12-18);
	// AND THE DAMAGE-TYPE CHOOSER'S AND THE CHOSEN ENCHANTMENT'S, the same way.
	TGuardValue<bool> GoesThrough(bAddAffixPressGoesThrough, true);
	TGuardValue<bool> TypeGoesThrough(bDamageTypePressGoesThrough, true);
	TGuardValue<bool> EnchantmentGoesThrough(bEnchantmentPressGoesThrough, true);
	// THE DISMANTLE TAB'S CONFIRM IS ALSO ITS FIRST PRESS, the view having no row to press (`4_dismantle.png`).
	if (!IsConfirmWaiting() && IsConfirmPressable())
	{
		HandleActionClicked(UCataclysmForgeLayout::DismantleButtonName());
		return;
	}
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

void UCataclysmForgeWidget::ClearSelection()
{
	SelectedAffix = INDEX_NONE;
	SelectedSocket = INDEX_NONE;
}

void UCataclysmForgeWidget::HandleViewBackClicked()
{
	HandleActionClicked(UCataclysmForgeLayout::ViewBackButtonName());
}

void UCataclysmForgeWidget::HandleCardRowClicked(FName ButtonName)
{
	int32 Index = INDEX_NONE;
	const bool bAffix = UCataclysmForgeLayout::CardAffixForButton(ButtonName, Index);
	const bool bSocket = !bAffix && UCataclysmForgeLayout::CardSocketForButton(ButtonName, Index);
	// ONLY THE TAB'S OWN PART: an affix on the Forge tab, a socket on the Jeweler tab.
	if ((bAffix && ShownTab != ECataclysmCraftTab::Forge) || (bSocket && ShownTab != ECataclysmCraftTab::Jeweler)
		|| (!bAffix && !bSocket) || !bHasChosen)
	{
		return;
	}
	// ANY OTHER PRESS CANCELS THE CRAFT WAITING (ruling h). THE PART SELECTED, PRESSED AGAIN, RETURNS TO THE OPENING VIEW.
	CancelThePendingUpgrade();
	Message.Reset();
	bAddAffixListOpen = false;
	int32& Selected = bAffix ? SelectedAffix : SelectedSocket;
	Selected = Selected == Index ? INDEX_NONE : Index;
	RefreshDisplay();
}

void UCataclysmForgeWidget::ComposeAffixViewRows()
{
	const auto Add = [this](ECataclysmCraftFamily Family, FName ButtonName, const FString& Label, bool bChosen)
	{
		FCataclysmCraftRow Row;
		Row.ButtonName = ButtonName;
		Row.Label = Label;
		Row.Family = Family;
		Row.bChosen = bChosen;
		Row.Cost = RowCostFor(ButtonName);
		ShownRows.Add(Row);
	};
	// THE AFFIX'S REROLL, PERFECT AND RAISE, THEN ITS SHIFT, in `8_forge_affix.png`'s words; each with the cost, refusal
	// and greying its row had in the one list. The heading names the affix, so the rows do not.
	const int32 Before = ShownRows.Num();
	for (const FCataclysmForgeAffixAction& Action : ShownAffixActions)
	{
		if (Action.Affix == SelectedAffix)
		{
			Add(ECataclysmCraftFamily::Affixes, Action.ButtonName,
				UCataclysmForgeLayout::AffixViewRowLabel(Action.Craft, SelectedRolled, bShownExalted),
				Action.ButtonName == PendingSocketAction);
		}
	}
	for (const FCataclysmForgeAffixChangeAction& Action : ShownAffixChangeActions)
	{
		if (Action.bShift && Action.Affix == SelectedAffix)
		{
			Add(ECataclysmCraftFamily::Affixes, Action.ButtonName, UCataclysmForgeLayout::ShiftViewRowLabel(),
				Action.ButtonName == PendingSocketAction);
		}
	}
	if (ShownRows.Num() == Before)
	{
		FCataclysmCraftRow Reason;
		Reason.ButtonName = UCataclysmForgeLayout::UnavailableButtonNameFor(0);
		Reason.Label = UCataclysmForgeLayout::UnavailableReasonFor(ECataclysmCraftFamily::Affixes, bHasChosen, ChosenTarget.bWorn);
		Reason.Family = ECataclysmCraftFamily::Affixes;
		Reason.bAvailable = false;
		ShownRows.Add(Reason);
	}
	AddResidueOptionRows();
}

void UCataclysmForgeWidget::AddResidueOptionRows()
{
	// THE RESIDUE OPTIONS THAT APPLY TO THESE CRAFTS (`8_forge_affix.png`'s "Residue option"): the Chaos Stabilizer and
	// the Tainted Shards, on or off as on every other tab. Not the cleanse, which is a craft on the whole piece. Both
	// apply to every craft that adds residue: the upgrade, the affixes', the sockets' and gems', the damage types' and
	// the enchantments' (`UCataclysmForge::OptionsOn`); not to a combine or a dismantle.
	bool bHeaded = false;
	for (const FCataclysmForgeOptionAction& Action : ShownOptionActions)
	{
		const bool bStabilizer = Action.ButtonName == UCataclysmForgeLayout::StabilizerButtonName();
		const bool bShards = Action.ButtonName == UCataclysmForgeLayout::ShardsButtonName();
		if (!bStabilizer && !bShards)
		{
			continue;
		}
		if (!bHeaded)
		{
			FCataclysmCraftRow Heading;
			Heading.Label = UCataclysmForgeLayout::ResidueOptionHeading();
			Heading.Family = ECataclysmCraftFamily::Residue;
			Heading.bHeading = true;
			Heading.bAvailable = false;
			ShownRows.Add(Heading);
			bHeaded = true;
		}
		const bool bOn = (bStabilizer && Options.bChaosStabilizer) || (bShards && Options.TaintedShards > 0);
		FCataclysmCraftRow Row;
		Row.ButtonName = Action.ButtonName;
		Row.Label = Action.Label;
		Row.Family = ECataclysmCraftFamily::Residue;
		Row.bChosen = bOn;
		Row.Cost = RowCostFor(Action.ButtonName);
		ShownRows.Add(Row);
	}
}

void UCataclysmForgeWidget::ComposeSocketViewRows()
{
	const auto Add = [this](FName ButtonName, const FString& Label)
	{
		FCataclysmCraftRow Row;
		Row.ButtonName = ButtonName;
		Row.Label = Label;
		Row.Family = ECataclysmCraftFamily::Sockets;
		Row.bChosen = ButtonName == PendingSocketAction;
		Row.Cost = RowCostFor(ButtonName);
		ShownRows.Add(Row);
	};
	const auto Line = [this](const FString& Words, bool bHeading)
	{
		FCataclysmCraftRow Row;
		Row.Label = Words;
		Row.Family = ECataclysmCraftFamily::Sockets;
		Row.bHeading = bHeading;
		Row.bAvailable = false;
		ShownRows.Add(Row);
	};
	// `9_jeweler_socket.png`: AN EMPTY SOCKET'S GEMS THAT FIT, or A FILLED ONE'S UNSOCKET; then the socket's own type
	// changes. Each part says why it offers nothing rather than leave a heading with nothing under it.
	Line(bShownFilledSocket ? UCataclysmForgeLayout::SocketGemHeading() : UCataclysmForgeLayout::SocketGemsHeading(),
		 /*bHeading*/ true);
	int32 Before = ShownRows.Num();
	for (const FCataclysmForgeSocketAction& Action : ShownSocketActions)
	{
		if (Action.Socket == SelectedSocket)
		{
			Add(Action.ButtonName, UCataclysmForgeLayout::SocketViewRowLabel(Action));
		}
	}
	if (ShownRows.Num() == Before && !bShownFilledSocket)
	{
		Line(UCataclysmForgeLayout::NoGemFitsText(), /*bHeading*/ false);
	}
	Line(UCataclysmForgeLayout::SocketWorkHeading(), /*bHeading*/ true);
	Before = ShownRows.Num();
	for (const FCataclysmForgeSocketWorkAction& Action : ShownSocketWorkActions)
	{
		if (!Action.bAdd && Action.Socket == SelectedSocket)
		{
			Add(Action.ButtonName, UCataclysmForgeLayout::SocketWorkViewRowLabel(Action));
		}
	}
	if (ShownRows.Num() == Before)
	{
		Line(UCataclysmForgeLayout::SocketKeepsItsTypeText(bShownFilledSocket), /*bHeading*/ false);
	}
	AddResidueOptionRows();
}

void UCataclysmForgeWidget::DrawViewHead()
{
	if (ViewHead)
	{
		ViewHead->SetVisibility(ViewTitle.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	if (ViewTitleLabel)
	{
		ViewTitleLabel->SetText(FText::FromString(ViewTitle));
	}
	if (ViewBackButton)
	{
		ViewBackButton->SetVisibility(bViewBack ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
	}
	if (ViewNoteLabel)
	{
		ViewNoteLabel->SetText(FText::FromString(ViewNote));
		ViewNoteLabel->SetVisibility(ViewNote.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
}

FString UCataclysmForgeWidget::ViewTitleShownForTests() const
{
	return ViewTitleLabel ? ViewTitleLabel->GetText().ToString() : FString();
}

bool UCataclysmForgeWidget::IsViewHeadShownForTests() const
{
	return ViewHead != nullptr && ViewHead->GetVisibility() != ESlateVisibility::Collapsed
		&& ViewHead->GetVisibility() != ESlateVisibility::Hidden;
}

const UCataclysmCraftCardRow* UCataclysmForgeWidget::CardRowForTests(FName ButtonName) const
{
	for (int32 Index = 0; CardLines != nullptr && Index < CardLines->GetChildrenCount(); ++Index)
	{
		const UCataclysmCraftCardRow* Row = Cast<UCataclysmCraftCardRow>(CardLines->GetChildAt(Index));
		if (Row != nullptr && Row->GetChoiceValue() == ButtonName)
		{
			return Row;
		}
	}
	return nullptr;
}

void UCataclysmForgeWidget::WriteLines()
{
	if (StonesLabel)
	{
		StonesLabel->SetText(FText::FromString(Stones));
		// NOT ON THE LEARNED TAB, which `5_learned.png` draws without the stones held.
		StonesLabel->SetVisibility(ShownTab == ECataclysmCraftTab::Learned ? ESlateVisibility::Collapsed
																		   : ESlateVisibility::SelfHitTestInvisible);
	}
	if (DetailLabel)
	{
		DetailLabel->SetText(FText::FromString(CardNote));
		DetailLabel->SetVisibility(CardNote.IsEmpty() ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
	}
	DrawViewHead();
	DrawPreview();
	if (MessageLabel)
	{
		// ON THE LEARNED TAB, where what is learned is kept, under the columns as `5_learned.png` has it. NOT WHILE THE
		// PREVIEW SHOWS THE ACTION WAITING, whose first press's question it would say again (2026-12-18).
		const bool bFooter = ShownTab == ECataclysmCraftTab::Learned && Message.IsEmpty();
		const bool bPreviewSays = IsConfirmWaiting() && !ShownPreview.IsEmpty();
		MessageLabel->SetText(FText::FromString(bFooter ? UCataclysmForgeLayout::LearnedFooter()
														: bPreviewSays ? FString() : Message));
		MessageLabel->SetVisibility(bFooter || (!bPreviewSays && !Message.IsEmpty()) ? ESlateVisibility::SelfHitTestInvisible
																					  : ESlateVisibility::Collapsed);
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
		ConfirmButton->SetIsEnabled(IsConfirmPressable());
	}
	if (CancelButton)
	{
		CancelButton->SetIsEnabled(IsConfirmWaiting());
	}
	// AND NEITHER ON THE LEARNED TAB, which offers nothing to confirm (`5_learned.png` draws no buttons).
	const ESlateVisibility ButtonsShown =
		ShownTab == ECataclysmCraftTab::Learned ? ESlateVisibility::Collapsed : ESlateVisibility::Visible;
	if (ConfirmButton)
	{
		ConfirmButton->SetVisibility(ButtonsShown);
	}
	if (CancelButton)
	{
		CancelButton->SetVisibility(ButtonsShown);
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

	// AN ITEM SLOT ON THE LEARNED TAB chooses whose affixes are listed. It chooses no piece.
	FString ItemSlot;
	if (UCataclysmForgeLayout::LearnedSlotForButton(ButtonName, ItemSlot))
	{
		ChosenSlot = ItemSlot;
		RefreshDisplay();
		return;
	}

	FCataclysmForgeTarget Target;
	if (UCataclysmForgeLayout::TargetForButton(ButtonName, Target))
	{
		// ANOTHER PIECE STARTS THE ADD-AN-AFFIX CHOOSER AGAIN, at its first plain affix (`RefreshDisplay`). Issue #47, slice F2.
		if (!(bHasChosen && Target == ChosenTarget))
		{
			AddAffixChosen = 0;
			// AND THE ADD-AN-AFFIX LIST, closed, with nothing chosen from it (2026-12-18).
			AddAffixPicked = NAME_None;
			bAddAffixListOpen = false;
			// AND THE ENCHANTER'S LIST, closed with nothing chosen from it (2026-12-30).
			bEnchantmentListOpen = false;
			EnchantmentPicked = NAME_None;
			// AND THE DAMAGE-TYPE LIST, closed with nothing chosen, and the part selected: a piece opens on its opening
			// view (the owner, 2026-12-18).
			bDamageTypeListOpen = false;
			DamageTypePicked = NAME_None;
			ClearSelection();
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
	// THE HEAD'S BACK RETURNS TO THE OPENING VIEW (the owner, 2026-12-18), cancelling the craft waiting as any other
	// press does.
	if (ButtonName == UCataclysmForgeLayout::ViewBackButtonName())
	{
		CancelThePendingUpgrade();
		Message.Reset();
		ClearSelection();
		bEnchantmentListOpen = false;
		RefreshDisplay();
		return;
	}
	// THE ENCHANTER'S LIST OF LEARNED ENCHANTMENTS (2026-12-30), as the damage-type list below: its row opens it, one press
	// of an enchantment closes it, names it on the row and makes the row's first press, so the foot quotes the craft. A
	// filter and "Show more" change only what is listed.
	ECataclysmEnchantmentFilter PressedFilter = ECataclysmEnchantmentFilter::All;
	const bool bFilterPressed = UCataclysmForgeLayout::EnchantmentFilterForButton(ButtonName, PressedFilter);
	if (bFilterPressed || ButtonName == UCataclysmForgeLayout::EnchantmentShowMoreButtonName())
	{
		if (bEnchantmentListOpen)
		{
			EnchantmentFilter = bFilterPressed ? PressedFilter : EnchantmentFilter;
			EnchantmentRowsShown = (bFilterPressed ? 0 : EnchantmentRowsShown) + UCataclysmForgeLayout::EnchantmentRowsAtOnce;
			RefreshDisplay();
		}
		return;
	}
	FName PressedEnchantment;
	if (UCataclysmForgeLayout::EnchantmentChoiceForButton(ButtonName, PressedEnchantment))
	{
		if (!bEnchantmentListOpen || !OfferedEnchantments.Contains(PressedEnchantment))
		{
			return;
		}
		CancelThePendingUpgrade();
		Message.Reset();
		EnchantmentPicked = PressedEnchantment;
		bEnchantmentListOpen = false;
		RefreshDisplay();
		TGuardValue<bool> EnchantmentGoesThrough(bEnchantmentPressGoesThrough, true);
		HandleActionClicked(UCataclysmForgeLayout::ChosenEnchantmentButtonName());
		return;
	}
	if (ButtonName == UCataclysmForgeLayout::ChosenEnchantmentButtonName() && bHasChosen)
	{
		if (!bEnchantmentPressGoesThrough)
		{
			CancelThePendingUpgrade();
			Message.Reset();
			bDamageTypeListOpen = false;
			bEnchantmentListOpen = true;
			// EVERY OPENING STARTS WITH THE WHOLE LIST.
			EnchantmentFilter = ECataclysmEnchantmentFilter::All;
			EnchantmentSearch.Reset();
			EnchantmentRowsShown = UCataclysmForgeLayout::EnchantmentRowsAtOnce;
			RefreshDisplay();
			if (EnchantmentSearchBox && bEnchantmentListOpen)
			{
				EnchantmentSearchBox->SetText(FText::GetEmpty());
				// AND IS READY TO BE TYPED INTO, with no click on the box first.
				EnchantmentSearchBox->SetKeyboardFocus();
			}
			return;
		}
		if (EnchantmentPicked.IsNone())
		{
			return;
		}
	}
	// THE ENCHANTER'S DAMAGE-TYPE LIST'S ROWS (the owner, 2026-12-18), as the add-an-affix list's: Back closes it; a type
	// closes it, names itself on the chooser row and makes the row's first press, so the foot quotes the craft.
	if (ButtonName == UCataclysmForgeLayout::DamageTypeListBackButtonName())
	{
		bDamageTypeListOpen = false;
		Message.Reset();
		RefreshDisplay();
		return;
	}
	FName ChosenType;
	if (UCataclysmForgeLayout::DamageTypeChoiceForButton(ButtonName, ChosenType))
	{
		if (!bDamageTypeListOpen || !ShownDamageTypesOpen.Contains(ChosenType))
		{
			return;
		}
		CancelThePendingUpgrade();
		Message.Reset();
		DamageTypePicked = ChosenType;
		bDamageTypeListOpen = false;
		RefreshDisplay();
		TGuardValue<bool> TypeGoesThrough(bDamageTypePressGoesThrough, true);
		HandleActionClicked(UCataclysmForgeLayout::InfuseChosenTypeButtonName());
		return;
	}
	// THE CHOOSER ROW'S OWN PRESS OPENS THE LIST, the type chosen on its ground; the confirm's press and a choice from the
	// list go through to the craft below, which is not made with no type chosen.
	if (ButtonName == UCataclysmForgeLayout::InfuseChosenTypeButtonName() && bHasChosen)
	{
		if (!bDamageTypePressGoesThrough)
		{
			CancelThePendingUpgrade();
			Message.Reset();
			bEnchantmentListOpen = false;
			bDamageTypeListOpen = ShownDamageTypeActions.ContainsByPredicate(
				[ButtonName](const FCataclysmForgeDamageTypeAction& Each) { return Each.ButtonName == ButtonName; });
			RefreshDisplay();
			return;
		}
		if (DamageTypePicked.IsNone())
		{
			return;
		}
	}
	// A PRESS OF ONE AFFIX'S OR ONE SOCKET'S ACTION SHOWS THAT PART'S VIEW, on its own tab, as pressing the part on the
	// card would: a press from a test's seam, or a confirm, then reads the view the row was in.
	{
		FCataclysmForgeAffixAction ForAffix;
		FCataclysmForgeAffixChangeAction ForShift;
		FCataclysmForgeSocketAction ForSocket;
		FCataclysmForgeSocketWorkAction ForSocketWork;
		if (ShownTab == ECataclysmCraftTab::Forge && bHasChosen)
		{
			if (UCataclysmForgeLayout::AffixActionForButton(ButtonName, ShownAffixActions, ForAffix))
			{
				SelectedAffix = ForAffix.Affix;
			}
			else if (UCataclysmForgeLayout::AffixChangeActionForButton(ButtonName, ShownAffixChangeActions, ForShift)
					 && ForShift.bShift)
			{
				SelectedAffix = ForShift.Affix;
			}
		}
		if (ShownTab == ECataclysmCraftTab::Jeweler && bHasChosen)
		{
			if (UCataclysmForgeLayout::SocketActionForButton(ButtonName, ShownSocketActions, ForSocket))
			{
				SelectedSocket = ForSocket.Socket;
			}
			else if (UCataclysmForgeLayout::SocketWorkActionForButton(ButtonName, ShownSocketWorkActions, ForSocketWork)
					 && !ForSocketWork.bAdd)
			{
				SelectedSocket = ForSocketWork.Socket;
			}
		}
	}
	// THE ADD-AN-AFFIX LIST'S ROWS (2026-12-18, the owner's request). Back closes it. A choosable affix closes it, names
	// itself on the add row and makes the add row's first press, so the preview and the confirm fill as for any action.
	// A GREYED ONE DOES NOTHING: it cannot be chosen.
	if (ButtonName == UCataclysmForgeLayout::AddAffixBackButtonName())
	{
		bAddAffixListOpen = false;
		Message.Reset();
		RefreshDisplay();
		return;
	}
	FName ChosenAffix;
	if (UCataclysmForgeLayout::AddAffixChoiceForButton(ButtonName, ChosenAffix))
	{
		const FCataclysmAddAffixChoice* Choice = ShownAddAffixChoices.FindByPredicate(
			[ChosenAffix](const FCataclysmAddAffixChoice& Each) { return Each.Affix == ChosenAffix; });
		if (!bAddAffixListOpen || Choice == nullptr || !Choice->bChoosable || !AddableAffixes.Contains(ChosenAffix))
		{
			return;
		}
		CancelThePendingUpgrade();
		Message.Reset();
		AddAffixPicked = ChosenAffix;
		bAddAffixListOpen = false;
		RefreshDisplay();
		TGuardValue<bool> GoesThrough(bAddAffixPressGoesThrough, true);
		HandleActionClicked(UCataclysmForgeLayout::AddAffixButtonName());
		return;
	}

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

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeSocketing> Quote = QuoteSocketing(Socketing);
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeSocketing& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeSocketWork> Quote = QuoteSocketWork(SocketWork);
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeSocketWork& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeAffixWork> Quote = QuoteAffixWork(AffixWork);
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeAffixWork& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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

	// AN AFFIX SHIFTED OR ADDED is asked on its first press and done on its second, as the other affix crafts are. Issue
	// #47, slice F2; the add row's list replaced its Previous and Next steps on 2026-12-18.
	FCataclysmForgeAffixChangeAction AffixChange;
	if (bHasChosen && UCataclysmForgeLayout::AffixChangeActionForButton(ButtonName, ShownAffixChangeActions, AffixChange))
	{
		// THE ADD ROW'S OWN PRESS OPENS THE LIST, the current choice on its ground (2026-12-18); any craft waiting is
		// cancelled, as any other press cancels it. With nothing learned that fits, it says why, as a greyed row's press
		// does. The confirm's press and a choice from the list go through to the craft below.
		if (ButtonName == UCataclysmForgeLayout::AddAffixButtonName() && !bAddAffixPressGoesThrough)
		{
			CancelThePendingUpgrade();
			Message.Reset();
			if (AddableAffixes.IsEmpty())
			{
				Message = UCataclysmForgeLayout::AddAffixNothingLearnedText();
			}
			else
			{
				bAddAffixListOpen = true;
			}
			RefreshDisplay();
			return;
		}
		// AN ADDITION WITH NOTHING CHOSEN FROM THE LIST IS NOT MADE: the list is what chooses.
		if (ButtonName == UCataclysmForgeLayout::AddAffixButtonName() && AddAffixPicked.IsNone())
		{
			return;
		}

		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();
		const FName Adding = AddingFor(AffixChange);

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeAffixChange> Quote = QuoteAffixChange(AffixChange, Adding);
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeAffixChange& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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
			// EVERY MATERIAL THE CRAFT TAKES AFTER ITS OWN: a hybrid's Potency Crystals, then the options' (issue #2915).
			TArray<FCataclysmForgeMaterialTake> AfterItsOwn = UCataclysmForge::CrystalsOf(Plan);
			AfterItsOwn.Append(Effect.Materials);
			Message = UCataclysmForge::AffixChangeQuestion(Plan, AffixTable)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), Plan.Material)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, Plan.Material, 1, AfterItsOwn)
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
			: UCataclysmForgeCraft::AddAffix(Context(), ChosenTarget, Adding, bThresholdWasAsked, Done, Said, Options);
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
			// THE ADDITION IS MADE, so the add row names no affix until the next is chosen.
			if (!Done.bShift)
			{
				AddAffixPicked = NAME_None;
			}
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

	// DISMANTLING BY RARITY (2026-12-18), ASKED ON ITS FIRST PRESS, WHICH DESTROYS NOTHING, AND DONE ON THE CONFIRM: every
	// carried piece of the rarities ticked that the single dismantle takes, by that dismantle, one by one in bag order.
	if (ButtonName == UCataclysmForgeLayout::DismantleCheckedButtonName())
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		CancelThePendingUpgrade();
		Message.Reset();
		if (ShownTab != ECataclysmCraftTab::Dismantle)
		{
			RefreshDisplay();
			return;
		}
		// THE PIECES AS THE BOXES AND THE BAG STAND NOW, and the button's refusal from them.
		const FCataclysmForgeDismantleBatch Batch = UCataclysmForgeCraft::DismantleBatchFor(Context(), TickedRarities());
		const FString Refusal = UCataclysmForgeLayout::DismantleCheckedRefusal(UCataclysmForgeCraft::RefusalNow(Context()),
																			   TickedRarities(), Batch.Num());
		if (!Refusal.IsEmpty())
		{
			Message = Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(0, 0);
			RefreshDisplay();
			return;
		}
		// THE SINGLE DISMANTLE, PIECE BY PIECE; THE FIRST THAT FAILS STOPS IT, and those before it stay dismantled.
		FCataclysmForgeDismantle Gave;
		int32 Dismantled = 0;
		FString Stopped;
		for (const int32 Cell : Batch.CarriedSlots)
		{
			FCataclysmForgeDismantle Done;
			FString Said;
			if (UCataclysmForgeCraft::Dismantle(Context(), FCataclysmForgeTarget::Carried(Cell), Done, Said)
				!= ECataclysmForgeResult::Done)
			{
				Stopped = Said.IsEmpty() ? FString(TEXT("a piece could not be dismantled")) : Said;
				break;
			}
			++Dismantled;
			Gave.Fragments += Done.Fragments;
			Gave.Dust += Done.Dust;
			Gave.RefundStones.Append(Done.RefundStones);
			Gave.BaseStones.Append(Done.BaseStones);
			Gave.Gems.Append(Done.Gems);
			Gave.Teaches.Append(Done.Teaches);
			Gave.TeachesEnchantments.Append(Done.TeachesEnchantments);
		}
		Message = UCataclysmForgeLayout::DismantleCheckedDoneText(Dismantled, Batch.Num(), Gave, Stopped);
		// A CHOSEN PIECE THAT WENT IS NO LONGER LISTED, so the refresh leaves nothing chosen.
		RefreshDisplay();
		return;
	}

	// THE DISMANTLE, ASKED ON ITS FIRST PRESS AND DONE ON ITS SECOND: the piece is destroyed. Issue #2848, slice S2.
	if (bHasChosen && ButtonName == UCataclysmForgeLayout::DismantleButtonName())
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		CancelThePendingUpgrade();
		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeDismantle> Quote = QuoteDismantle();
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeDismantle& Plan = Quote.Plan;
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
		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeCleanse> Quote = QuoteCleanse();
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeCleanse& Plan = Quote.Plan;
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

	// A BASE CHOSEN BY ONE PRESS OF ITS ROW AND MADE BY THE CONFIRM, as a socket's craft is. Change Base, 2026-12-30.
	FCataclysmForgeBaseAction BaseChange;
	if (bHasChosen && UCataclysmForgeLayout::BaseActionForButton(ButtonName, ShownBaseActions, BaseChange))
	{
		const bool bSecondPress = PendingSocketAction == ButtonName;
		const bool bThresholdWasAsked = bSecondPress && bThresholdAsked;
		CancelThePendingUpgrade();

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeBaseChange> Quote = QuoteBaseChange(BaseChange);
		const FCataclysmForgeBaseChange& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
		if (!Quote.Refusal.IsEmpty())
		{
			Message = Quote.Refusal;
			RefreshDisplay();
			return;
		}
		if (!bSecondPress)
		{
			PendingSocketAction = ButtonName;
			SetPendingCost(Plan.Gold + Effect.Gold, Effect.Days);
			Message = UCataclysmForge::ChangeBaseQuestion(Plan)
				+ UCataclysmForge::DiscountText(UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget), NAME_None)
				+ UCataclysmForgeCraft::KeptTextFor(Context(), ChosenTarget, NAME_None, 0, Effect.Materials)
				+ UCataclysmForge::OptionsQuestion(Effect, Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days)
				+ UCataclysmForge::CostsText(Effect, Plan.ResidueBefore)
				+ UCataclysmForgeCraft::AffixNodesTextFor(Context(), /*bDrawsARoll=*/false)
				+ TimersRunningOutIn(Effect.Days);
			RefreshDisplay();
			return;
		}

		FCataclysmForgeBaseChange Done;
		FString Said;
		const ECataclysmForgeResult Result = UCataclysmForgeCraft::ChangeBase(
			Context(), ChosenTarget, BaseChange.Base, bThresholdWasAsked, Done, Said, Options);
		switch (Result)
		{
		case ECataclysmForgeResult::AsksAboutTheThreshold:
			PendingSocketAction = ButtonName;
			bThresholdAsked = true;
			Message = Said + TEXT(" Press it again to go on.");
			break;
		case ECataclysmForgeResult::Done:
			Message = UCataclysmForge::ChangeBaseDoneText(Done) + WhatTheDaysDid();
			break;
		case ECataclysmForgeResult::Refused:
		default:
			Message = Said;
			break;
		}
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

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeDamageTypeWork> Quote = QuoteDamageTypeWork(DamageTypeWork);
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeDamageTypeWork& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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

		// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
		const TCataclysmForgeQuote<FCataclysmForgeEnchantmentWork> Quote = QuoteEnchantmentWork(EnchantmentWork);
		FString Refusal = Quote.Refusal;
		const FCataclysmForgeEnchantmentWork& Plan = Quote.Plan;
		const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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
		const ECataclysmForgeResult Result = EnchantmentWork.bChosen
			? UCataclysmForgeCraft::ImprintChosen(Context(), ChosenTarget, EnchantmentWork.Positive, bThresholdWasAsked,
												  Done, Said, Options)
			: EnchantmentWork.bImprint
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
	// THE RULES', THE PLAN'S AND THE OPTIONS' REFUSAL, IN THAT ORDER, from the quote the row's columns show.
	const TCataclysmForgeQuote<FCataclysmForgeUpgrade> Quote = QuoteUpgrade();
	FString Refusal = Quote.Refusal;
	const FCataclysmForgeUpgrade& Plan = Quote.Plan;
	const FCataclysmForgeOptionEffect& Effect = Quote.Effect;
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

FText UCataclysmForgeWidget::ConfirmLabelTextForTests() const
{
	return ConfirmLabel ? ConfirmLabel->GetText() : FText::GetEmpty();
}

int32 UCataclysmForgeWidget::TabsInTheRowForTests() const
{
	return TabRow ? TabRow->GetChildrenCount() : -1;
}

int32 UCataclysmForgeWidget::UnderlinedTabForTests() const
{
	if (!TabRow)
	{
		return -1;
	}
	int32 Found = -1;
	for (int32 Index = 0; Index < TabRow->GetChildrenCount(); ++Index)
	{
		const UCataclysmCraftTab* CraftTab = Cast<UCataclysmCraftTab>(TabRow->GetChildAt(Index));
		if (CraftTab && CraftTab->IsUnderlined())
		{
			if (Found != -1)
			{
				return -2;
			}
			Found = Index;
		}
	}
	return Found;
}

// ---- Crafting screen slice 2a: the item list and the item card, read back from their widgets for a test.

TArray<FString> UCataclysmForgeWidget::PieceListForTests() const
{
	TArray<FString> Out;
	for (int32 Index = 0; PieceBox != nullptr && Index < PieceBox->GetChildrenCount(); ++Index)
	{
		const UWidget* Child = PieceBox->GetChildAt(Index);
		if (const UCataclysmCraftPiece* Piece = Cast<UCataclysmCraftPiece>(Child))
		{
			Out.Add(FString::Printf(TEXT("%s | %s%s"), *Piece->NameShown(), *Piece->WhereShown(),
									Piece->IsGroundShown() ? TEXT(" | chosen") : TEXT("")));
		}
		else if (const UCataclysmCraftLine* Line = Cast<UCataclysmCraftLine>(Child))
		{
			Out.Add(Line->LineShown().Left);
		}
	}
	return Out;
}

FLinearColor UCataclysmForgeWidget::PieceNameColourForTests(int32 Index) const
{
	const UCataclysmCraftPiece* Piece = PieceBox != nullptr && Index >= 0 && Index < PieceBox->GetChildrenCount()
		? Cast<UCataclysmCraftPiece>(PieceBox->GetChildAt(Index))
		: nullptr;
	return Piece != nullptr ? Piece->NameColourShown() : FLinearColor::Transparent;
}

FString UCataclysmForgeWidget::CardNameForTests() const
{
	return CardName ? CardName->GetText().ToString() : FString();
}

FLinearColor UCataclysmForgeWidget::CardNameColourForTests() const
{
	return CardName ? CardName->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

FString UCataclysmForgeWidget::CardSubForTests() const
{
	return CardSub ? CardSub->GetText().ToString() : FString();
}

TArray<FCataclysmCraftLine> UCataclysmForgeWidget::CardLinesForTests() const
{
	TArray<FCataclysmCraftLine> Out;
	for (int32 Index = 0; CardLines != nullptr && Index < CardLines->GetChildrenCount(); ++Index)
	{
		if (const UCataclysmCraftLine* Line = Cast<UCataclysmCraftLine>(CardLines->GetChildAt(Index)))
		{
			Out.Add(Line->LineShown());
		}
		// AND THE PRESSABLE ONES, an affix on the Forge tab and a socket on the Jeweler tab (2026-12-18).
		else if (const UCataclysmCraftCardRow* Row = Cast<UCataclysmCraftCardRow>(CardLines->GetChildAt(Index)))
		{
			Out.Add(Row->LineShown());
		}
	}
	return Out;
}

// ---- One quote per craft, and an action row's cost from it. Crafting screen slice 2b.

TCataclysmForgeQuote<FCataclysmForgeSocketing> UCataclysmForgeWidget::QuoteSocketing(const FCataclysmForgeSocketAction& Socketing) const
{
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
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeSocketWork> UCataclysmForgeWidget::QuoteSocketWork(const FCataclysmForgeSocketWorkAction& SocketWork) const
{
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
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeAffixWork> UCataclysmForgeWidget::QuoteAffixWork(const FCataclysmForgeAffixAction& AffixWork) const
{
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
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeAffixChange> UCataclysmForgeWidget::QuoteAffixChange(const FCataclysmForgeAffixChangeAction& AffixChange, FName Adding) const
{
	FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
	const FCataclysmForgeAffixChange Plan = AffixChange.bShift
		? UCataclysmForgeCraft::ShiftAffixPlanFor(Context(), ChosenTarget, AffixChange.Affix)
		: UCataclysmForgeCraft::AddAffixPlanFor(Context(), ChosenTarget, Adding);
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
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeDismantle> UCataclysmForgeWidget::QuoteDismantle() const
{
	FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
	const FCataclysmForgeDismantle Plan = UCataclysmForgeCraft::DismantlePlanFor(Context(), ChosenTarget);
	if (Refusal.IsEmpty() && !Plan.bPossible)
	{
		Refusal = Plan.Refusal;
	}
	return {Plan, FCataclysmForgeOptionEffect(), Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeCleanse> UCataclysmForgeWidget::QuoteCleanse() const
{
	FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
	const FCataclysmForgeCleanse Plan = UCataclysmForgeCraft::CleansePlanFor(Context(), ChosenTarget);
	if (Refusal.IsEmpty() && !Plan.bPossible)
	{
		Refusal = Plan.Refusal;
	}
	return {Plan, FCataclysmForgeOptionEffect(), Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeBaseChange> UCataclysmForgeWidget::QuoteBaseChange(const FCataclysmForgeBaseAction& BaseChange) const
{
	FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
	const FCataclysmForgeBaseChange Plan = UCataclysmForgeCraft::ChangeBasePlanFor(Context(), ChosenTarget, BaseChange.Base);
	if (Refusal.IsEmpty() && !Plan.bPossible)
	{
		Refusal = Plan.Refusal;
	}
	// THE OPTIONS' EFFECT, FROM THE FUNCTION THE CRAFT WILL USE, and a refused option refuses the press (slice F5). NO
	// MATERIAL: the tree reads a material of none, as `UCataclysmForgeCraft::ChangeBase` does.
	const FCataclysmForgeOptionEffect Effect = UCataclysmForgeCraft::OptionsFor(
		Context(), Plan.ResidueBefore, Plan.ResidueAfter, Plan.Days, Plan.Gold, Options,
		UCataclysmForgeCraft::PricingFor(Context(), ChosenTarget),
		UCataclysmForgeCraft::CostsFor(Context(), ChosenTarget, NAME_None));
	if (Refusal.IsEmpty() && !Effect.bPossible)
	{
		Refusal = Effect.Refusal;
	}
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeDamageTypeWork> UCataclysmForgeWidget::QuoteDamageTypeWork(const FCataclysmForgeDamageTypeAction& DamageTypeWork) const
{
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
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeEnchantmentWork> UCataclysmForgeWidget::QuoteEnchantmentWork(const FCataclysmForgeEnchantmentAction& EnchantmentWork) const
{
	FString Refusal = UCataclysmForgeCraft::RefusalNow(Context());
	const FCataclysmForgeEnchantmentWork Plan = EnchantmentWork.bChosen
		? UCataclysmForgeCraft::ChosenEnchantmentPlanFor(Context(), ChosenTarget, EnchantmentWork.Positive)
		: EnchantmentWork.bImprint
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
	return {Plan, Effect, Refusal};
}

TCataclysmForgeQuote<FCataclysmForgeUpgrade> UCataclysmForgeWidget::QuoteUpgrade() const
{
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
	return {Plan, Effect, Refusal};
}

FName UCataclysmForgeWidget::AddingFor(const FCataclysmForgeAffixChangeAction& AffixChange) const
{
	return !AffixChange.bShift && AddableAffixes.IsValidIndex(AddAffixChosen) ? AddableAffixes[AddAffixChosen] : NAME_None;
}

FCataclysmForgeRowCost UCataclysmForgeWidget::RowCostFor(FName ButtonName) const
{
	FCataclysmForgeRowCost Cost;
	const auto Costed = [&Cost](const FString& Refusal, FName Material, int32 Count, int32 Held, int64 Gold, int32 Days)
	{
		Cost.bCosted = true;
		Cost.bPossible = Refusal.IsEmpty();
		Cost.Refusal = Refusal;
		Cost.Material = Material;
		Cost.MaterialCount = Material.IsNone() ? 0 : Count;
		Cost.MaterialHeld = Held;
		Cost.Gold = Gold;
		Cost.Days = Days;
		return Cost;
	};

	// THE RESIDUE BEFORE AND AFTER, with the options, for the foot's preview (2026-12-18).
	const auto WithResidue = [&Cost](float Before, float After)
	{
		Cost.bResidue = true;
		Cost.ResidueBefore = Before;
		Cost.ResidueAfter = After;
		return Cost;
	};

	const auto MaterialHeldFor = [this](FName Material)
	{
		const ACataclysmPlayerCharacter* Character = UCataclysmForgeCraft::CharacterIn(Context());
		const UCataclysmInventoryComponent* Inventory = Character ? Character->GetInventory() : nullptr;
		return Inventory ? Inventory->CountOfMaterial(Material) : 0;
	};

	// A COMBINE'S ROW: the stones or gems of the rung it takes, held, its gold and no day. The words say "2 x", so the
	// material column names the material and the count held only, as the mocks draw it. Slice 2b.
	for (const int32 Level : ShownCombineLevels)
	{
		if (ButtonName == UCataclysmForgeLayout::CombineButtonNameFor(Level))
		{
			const FCataclysmForgeCombine Plan = UCataclysmForgeCraft::CombinePlanFor(Context(), Level);
			const FString Now = UCataclysmForgeCraft::RefusalNow(Context());
			return Costed(!Now.IsEmpty() ? Now : (Plan.bPossible ? FString() : Plan.Refusal),
						  UCataclysmForge::StoneFor(Level), 1, Plan.StonesHeld, Plan.Gold, 0);
		}
	}
	FCataclysmForgeGemCombineAction GemCombine;
	if (UCataclysmForgeLayout::GemCombineActionForButton(ButtonName, ShownGemCombines, GemCombine))
	{
		const FCataclysmForgeGemCombine Plan =
			UCataclysmForgeCraft::GemCombinePlanFor(Context(), GemCombine.Gem, GemCombine.Rarity);
		const FString Now = UCataclysmForgeCraft::RefusalNow(Context());
		Costed(!Now.IsEmpty() ? Now : (Plan.bPossible ? FString() : Plan.Refusal), NAME_None, 1, Plan.GemsHeld,
			   Plan.Gold, 0);
		Cost.MaterialWords = UCataclysmGems::NameOf(GemCombine.Gem);
		return Cost;
	}

	// EVERY OTHER ROW IS A CRAFT ON THE CHOSEN PIECE; the combines above need none.
	if (!bHasChosen)
	{
		return Cost;
	}

	// EACH CRAFT'S ROW, BY THE SAME MATCH ITS PRESS USES, costed from the same quote.
	FCataclysmForgeSocketAction Socketing;
	if (UCataclysmForgeLayout::SocketActionForButton(ButtonName, ShownSocketActions, Socketing))
	{
		const auto Quote = QuoteSocketing(Socketing);
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold + Quote.Effect.Gold,
			   Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	FCataclysmForgeSocketWorkAction SocketWork;
	if (UCataclysmForgeLayout::SocketWorkActionForButton(ButtonName, ShownSocketWorkActions, SocketWork))
	{
		const auto Quote = QuoteSocketWork(SocketWork);
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold + Quote.Effect.Gold,
			   Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	FCataclysmForgeAffixAction AffixWork;
	if (UCataclysmForgeLayout::AffixActionForButton(ButtonName, ShownAffixActions, AffixWork))
	{
		const auto Quote = QuoteAffixWork(AffixWork);
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold + Quote.Effect.Gold,
			   Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	FCataclysmForgeAffixChangeAction AffixChange;
	if (UCataclysmForgeLayout::AffixChangeActionForButton(ButtonName, ShownAffixChangeActions, AffixChange))
	{
		const auto Quote = QuoteAffixChange(AffixChange, AddingFor(AffixChange));
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold + Quote.Effect.Gold,
			   Quote.Effect.Days);
		for (const FCataclysmForgeMaterialTake& Crystals : UCataclysmForge::CrystalsOf(Quote.Plan))
		{
			Cost.SecondMaterial = Crystals.Material;
			Cost.SecondCount = Crystals.Count;
			Cost.SecondHeld = Quote.Plan.PotencyCrystalsHeld;
		}
		// THE ADD ROW WITH NOTHING LEARNED THAT FITS IS GREYED WITH WHY (2026-12-18): its press says the same.
		if (!AffixChange.bShift && AddableAffixes.IsEmpty())
		{
			Cost.bPossible = false;
			Cost.Refusal = UCataclysmForgeLayout::AddAffixNothingLearnedText();
		}
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	FCataclysmForgeBaseAction BaseChange;
	if (UCataclysmForgeLayout::BaseActionForButton(ButtonName, ShownBaseActions, BaseChange))
	{
		// NO MATERIAL: the column stays empty, and the gold and the days are the price.
		const auto Quote = QuoteBaseChange(BaseChange);
		Costed(Quote.Refusal, NAME_None, 0, 0, Quote.Plan.Gold + Quote.Effect.Gold, Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	FCataclysmForgeDamageTypeAction DamageTypeWork;
	if (UCataclysmForgeLayout::DamageTypeActionForButton(ButtonName, ShownDamageTypeActions, DamageTypeWork))
	{
		// THE CHOOSER BEFORE A CHOICE IS QUOTED FOR THE FIRST TYPE IT LISTS: every specific infusion costs the same.
		if (DamageTypeWork.Craft == ECataclysmForgeDamageTypeCraft::InfuseSpecific && DamageTypeWork.Type.IsNone()
			&& !ShownDamageTypesOpen.IsEmpty())
		{
			DamageTypeWork.Type = ShownDamageTypesOpen[0];
		}
		const auto Quote = QuoteDamageTypeWork(DamageTypeWork);
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold + Quote.Effect.Gold,
			   Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	FCataclysmForgeEnchantmentAction EnchantmentWork;
	if (UCataclysmForgeLayout::EnchantmentActionForButton(ButtonName, ShownEnchantmentActions, EnchantmentWork))
	{
		// THE LIST'S ROW BEFORE A CHOICE IS QUOTED FOR THE FIRST IT LISTS: every chosen enchantment costs the same.
		if (EnchantmentWork.bChosen && EnchantmentWork.Positive.IsNone() && !OfferedEnchantments.IsEmpty())
		{
			EnchantmentWork.Positive = OfferedEnchantments[0];
		}
		const auto Quote = QuoteEnchantmentWork(EnchantmentWork);
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold + Quote.Effect.Gold,
			   Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	// AN OPTION'S ROW, as the mocks draw it: what it adds to a craft, and the days it takes off ("-" for none). Slice 2b.
	if (ButtonName == UCataclysmForgeLayout::StabilizerButtonName())
	{
		const FName Stabilizer(UCataclysmForge::ChaosStabilizerRow);
		Costed(FString(), Stabilizer, 1, MaterialHeldFor(Stabilizer),
			   UCataclysmForgeCraft::StabilizerGoldFor(Context(), ChosenTarget), 0);
		Cost.GoldWords = TEXT("+") + FText::AsNumber(Cost.Gold).ToString();
		Cost.DaysWords = TEXT("-");
		return Cost;
	}
	if (ButtonName == UCataclysmForgeLayout::ShardsButtonName())
	{
		const FName Shard(UCataclysmForge::TaintedShardRow);
		Costed(FString(), Shard, 1, MaterialHeldFor(Shard), 0, 0);
		Cost.GoldWords = TEXT("-");
		Cost.DaysWords = FString::Printf(TEXT("-%d"), UCataclysmForge::DaysPerTaintedShard);
		return Cost;
	}
	if (ButtonName == UCataclysmForgeLayout::CleanseButtonName())
	{
		// NO OPTION APPLIES TO A CLEANSE, as its press says.
		const auto Quote = QuoteCleanse();
		Costed(Quote.Refusal, Quote.Plan.Material, 1, Quote.Plan.MaterialHeld, Quote.Plan.Gold, Quote.Plan.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Plan.ResidueAfter);
	}
	if (ButtonName == UCataclysmForgeLayout::DismantleButtonName())
	{
		// A DISMANTLE TAKES NO MATERIAL, GOLD OR DAY: its press asks for none (`SetPendingCost(0, 0)`).
		const auto Quote = QuoteDismantle();
		return Costed(Quote.Refusal, NAME_None, 0, 0, 0, 0);
	}
	if (ButtonName == UCataclysmForgeLayout::UpgradeButtonName())
	{
		const auto Quote = QuoteUpgrade();
		Costed(Quote.Refusal, Quote.Plan.Stone, Quote.Plan.StonesNeeded, Quote.Plan.StonesHeld,
			   Quote.Plan.Gold + Quote.Effect.Gold, Quote.Effect.Days);
		return WithResidue(Quote.Plan.ResidueBefore, Quote.Effect.ResidueAfter);
	}
	return Cost;
}

// ---- The Learned tab, read back from its widgets for a test.

FLinearColor UCataclysmForgeWidget::CardLineLeftColourForTests(int32 Index) const
{
	const UCataclysmCraftLine* Line = CardLines != nullptr && Index >= 0 && Index < CardLines->GetChildrenCount()
		? Cast<UCataclysmCraftLine>(CardLines->GetChildAt(Index))
		: nullptr;
	return Line != nullptr ? Line->LeftColourShown() : FLinearColor::Transparent;
}

const UCataclysmCraftActionRow* UCataclysmForgeWidget::ActionRowForTests(FName ButtonName) const
{
	if (ActionBox == nullptr)
	{
		return nullptr;
	}
	for (int32 Index = 0; Index < ActionBox->GetChildrenCount(); ++Index)
	{
		const UCataclysmCraftActionRow* Row = Cast<UCataclysmCraftActionRow>(ActionBox->GetChildAt(Index));
		if (Row != nullptr && Row->GetChoiceValue() == ButtonName)
		{
			return Row;
		}
	}
	return nullptr;
}

bool UCataclysmForgeWidget::IsActionHeaderShownForTests() const
{
	return ActionHeader != nullptr && ActionHeader->GetVisibility() != ESlateVisibility::Collapsed
		&& ActionHeader->GetVisibility() != ESlateVisibility::Hidden;
}

FLinearColor UCataclysmForgeWidget::ActionTextColourForTests(int32 Index) const
{
	const UWidget* Child = ActionBox != nullptr && Index >= 0 && Index < ActionBox->GetChildrenCount()
		? ActionBox->GetChildAt(Index)
		: nullptr;
	if (const UCataclysmCraftLine* Line = Cast<UCataclysmCraftLine>(Child))
	{
		return Line->LeftColourShown();
	}
	const UTextBlock* Text = Cast<UTextBlock>(Child);
	return Text != nullptr ? Text->GetColorAndOpacity().GetSpecifiedColor() : FLinearColor::Transparent;
}

const UCataclysmCraftLine* UCataclysmForgeWidget::ActionLineForTests(int32 Index) const
{
	return ActionBox != nullptr && Index >= 0 && Index < ActionBox->GetChildrenCount()
		? Cast<UCataclysmCraftLine>(ActionBox->GetChildAt(Index))
		: nullptr;
}

bool UCataclysmForgeWidget::IsCardFrameShownForTests() const
{
	return CardFrame != nullptr && CardFrame->Background.DrawAs != ESlateBrushDrawType::NoDrawType;
}

bool UCataclysmForgeWidget::AreConfirmButtonsShownForTests() const
{
	return ConfirmButton != nullptr && CancelButton != nullptr
		&& ConfirmButton->GetVisibility() != ESlateVisibility::Collapsed
		&& CancelButton->GetVisibility() != ESlateVisibility::Collapsed;
}

FString UCataclysmForgeWidget::MessageShownForTests() const
{
	return MessageLabel ? MessageLabel->GetText().ToString() : FString();
}
