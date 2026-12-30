// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmSkillAssignmentWidget.h"
// A skill priced for the tooltip: its template, stamped from its row, and the pools it is paid from. Issue #2804.
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmSkillTemplates.h"
#include "AbilitySystem/CataclysmStatPipeline.h"
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
#include "AbilitySystem/CataclysmWeaponSkills.h"
#include "AbilitySystemComponent.h"
#include "UObject/Package.h"

#include "Character/CataclysmPlayerCharacter.h"
#include "Components/Button.h"
#include "Components/PanelWidget.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Data/CataclysmDataRows.h"
#include "Engine/DataTable.h"
#include "Interface/CataclysmChoiceButton.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmSkillPictures.h"
#include "Interface/CataclysmSkillBar.h"
#include "Interface/CataclysmTagWords.h"
#include "Items/CataclysmEquipmentComponent.h"
#include "Items/CataclysmItem.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "Player/CataclysmPlayerState.h"

const TCHAR* UCataclysmSkillAssignmentWidget::NoSlotSelectedRefusal = TEXT("Click a slot first, then a skill.");
const TCHAR* UCataclysmSkillAssignmentWidget::NotBuiltYetMark = TEXT(", not built yet");
const TCHAR* UCataclysmSkillAssignmentWidget::ClearLabelText = TEXT("Clear the slot");

namespace
{
	/** Between a weapon type and a damage type, as the plan's tool tip and kept line write it: a middle dot. */
	const TCHAR* const SkillScreenDot = TEXT(" \u00B7 ");

	/** A skill's name as the player reads it. The row name only for a row the workbook gave no name. */
	FString SkillScreenName(const FCataclysmWeaponSkill& Skill)
	{
		return Skill.Name.IsEmpty() ? Skill.RowName.ToString() : Skill.Name;
	}
}

FString UCataclysmSkillAssignmentWidget::BasicAttackLineFor(const FString& WeaponType)
{
	return WeaponType.IsEmpty() ? FString(TEXT("Basic attack: none"))
								: FString::Printf(TEXT("Basic attack: from the %s"), *WeaponType);
}

const TArray<ECataclysmAbilitySlot>& UCataclysmSkillAssignmentWidget::ColumnOrder()
{
	// THE OWNER'S ORDER, AND SUPPORT LAST: their list was "Basic, Heavy, Special, Aura, Ultimate, Movement", which left
	// Support out, and it was ruled on 2026-12-03 to go at the end rather than be left off a page that must show every
	// skill.
	static const TArray<ECataclysmAbilitySlot> Order = {
		ECataclysmAbilitySlot::BasicAttack, ECataclysmAbilitySlot::Heavy,   ECataclysmAbilitySlot::Special,
		ECataclysmAbilitySlot::Aura,        ECataclysmAbilitySlot::Ultimate, ECataclysmAbilitySlot::Movement,
		ECataclysmAbilitySlot::Support,
	};
	return Order;
}

TArray<FCataclysmSkillScreenColumn> UCataclysmSkillAssignmentWidget::ColumnsFor(
	const TArray<FCataclysmWeaponSkill>& Pool, const TArray<FCataclysmWeaponSkill>& BasicAttacks)
{
	TArray<FCataclysmSkillScreenColumn> Columns;
	for (const ECataclysmAbilitySlot Slot : ColumnOrder())
	{
		Columns.AddDefaulted_GetRef().Slot = Slot;
	}

	// BY THE SLOT A SKILL WAS MADE FOR AND NOT THE KEY IT SITS ON: a skill moved to another key keeps its slot's rules
	// (layer 3's O1), and the page is where the player looks for it by kind.
	auto Place = [&Columns](const FCataclysmWeaponSkill& Skill)
	{
		const ECataclysmAbilitySlot Designed = UCataclysmWeaponSkills::DesignedSlotOf(Skill);
		if (FCataclysmSkillScreenColumn* Column = Columns.FindByPredicate(
				[Designed](const FCataclysmSkillScreenColumn& Each) { return Each.Slot == Designed; }))
		{
			Column->Skills.Add(Skill);
		}
	};
	for (const FCataclysmWeaponSkill& Basic : BasicAttacks)
	{
		Place(Basic);
	}
	for (const FCataclysmWeaponSkill& Skill : Pool)
	{
		// THE BASIC COLUMN IS THE HELD WEAPONS' AND NOTHING ELSE'S: a pool entry made for the basic key, which the
		// matrix does not make today, would be a second button for one weapon.
		if (UCataclysmWeaponSkills::DesignedSlotOf(Skill) != ECataclysmAbilitySlot::BasicAttack)
		{
			Place(Skill);
		}
	}
	return Columns;
}

FString FCataclysmSkillScreenRow::AsLine() const
{
	const TCHAR* Standing = HeldRow.IsNone() ? TEXT("empty") : (bChosen ? TEXT("chosen") : TEXT("default"));
	return FString::Printf(TEXT("%s: %s (%s)"), *ACataclysmPlayerState::SkillSlotName(Key), *HeldName, Standing);
}

// ---------------------------------------------------------------------------
// Opening, and redrawing
// ---------------------------------------------------------------------------

void UCataclysmSkillAssignmentWidget::NativeConstruct()
{
	Super::NativeConstruct();

	if (TitleLabel)
	{
		TitleLabel->SetText(Title);
	}

	Refresh();
}

void UCataclysmSkillAssignmentWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// THE WORN WEAPONS CAN CHANGE WHILE THE SCREEN IS OPEN, and the pool with them (ruled Q9). Asked by the count, so
	// nothing is redrawn and no tool tip is rebuilt on a frame where nothing changed: a tool tip set every frame is
	// never shown (`UCataclysmEquipmentComponent::ChangeCount`, issue #1192).
	RefreshIfGearChanged();
}

void UCataclysmSkillAssignmentWidget::Refresh()
{
	const ACataclysmPlayerCharacter* Character = ShownCharacter();
	const UCataclysmEquipmentComponent* Equipment = Character ? Character->GetEquipment() : nullptr;
	LastChangeCount = Equipment ? Equipment->ChangeCount() : 0;

	ReadModel();
	RedrawPanels();
	WriteLabels();
}

bool UCataclysmSkillAssignmentWidget::RefreshIfGearChanged()
{
	const ACataclysmPlayerCharacter* Character = ShownCharacter();
	const UCataclysmEquipmentComponent* Equipment = Character ? Character->GetEquipment() : nullptr;
	if ((Equipment ? Equipment->ChangeCount() : 0) == LastChangeCount)
	{
		return false;
	}
	Refresh();
	return true;
}

ACataclysmPlayerState* UCataclysmSkillAssignmentWidget::ShownState() const
{
	// THE GAME'S OWN PLAYER FIRST, ALWAYS; the test seam only when there is no owning player state, which is the case
	// a headless test is in and nothing in a running game ever is.
	if (ACataclysmPlayerState* Owning = GetOwningPlayerState<ACataclysmPlayerState>())
	{
		return Owning;
	}
	return PlayerStateForTests;
}

ACataclysmPlayerCharacter* UCataclysmSkillAssignmentWidget::ShownCharacter() const
{
	const ACataclysmPlayerState* State = ShownState();
	return State ? Cast<ACataclysmPlayerCharacter>(State->GetPawn()) : nullptr;
}

const UCataclysmWeaponSlotsComponent* UCataclysmSkillAssignmentWidget::ShownWeaponSlots() const
{
	const ACataclysmPlayerCharacter* Character = ShownCharacter();
	return Character ? Character->FindComponentByClass<UCataclysmWeaponSlotsComponent>() : nullptr;
}

void UCataclysmSkillAssignmentWidget::ReadModel()
{
	ShownRows.Reset();
	ShownPool.Reset();
	ShownColumns.Reset();
	ShownBasicFrom.Reset();

	const ACataclysmPlayerState* State = ShownState();
	const UCataclysmWeaponSlotsComponent* Slots = ShownWeaponSlots();
	const TArray<FCataclysmSkillChoice> Choices =
		State ? State->GetSkillAssignment() : TArray<FCataclysmSkillChoice>();
	TArray<FCataclysmWeaponSkill> BasicAttacks;
	if (Slots)
	{
		ShownPool = Slots->GetSkillPool();
		ShownBasicFrom = Slots->GetBasicAttackWeaponType();

		// ONE BASIC ATTACK PER HELD WEAPON TYPE THAT HAS ONE, in slot order: two Daggers are one choice, because the
		// choice is a type, and a Shield has none. With the element it is granted with, as the slots grant it.
		const UDataTable* BaseTable = UCataclysmItemModifiers::LoadBaseTable();
		TSet<FString> Seen;
		for (const FString& WeaponType : Slots->GetWornWeaponTypes())
		{
			if (Seen.Contains(WeaponType.ToLower()))
			{
				continue;
			}
			Seen.Add(WeaponType.ToLower());
			const FCataclysmWeaponSkill Basic =
				UCataclysmWeaponSlotsComponent::BasicAttackCarrying(BaseTable, WeaponType, Slots->GetDamageType());
			if (Basic.Slot != ECataclysmAbilitySlot::None)
			{
				BasicAttacks.Add(Basic);
			}
		}
	}
	ShownColumns = ColumnsFor(ShownPool, BasicAttacks);

	// THE SIX KEYS IN THE SKILL BAR'S ORDER, so the screen and the bar read alike (ruled Q8). The basic attack is not
	// one of them: it comes from the weapon and cannot be chosen (layer 3's O2).
	for (const ECataclysmAbilitySlot Key : UCataclysmSkillBar::SlotsShown())
	{
		FCataclysmSkillScreenRow& Row = ShownRows.AddDefaulted_GetRef();
		Row.Key = Key;
		const FCataclysmWeaponSkill* Held = Slots ? Slots->GetAvailableSkills().FindByPredicate(
			[Key](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Key; }) : nullptr;
		Row.HeldName = Held ? SkillScreenName(*Held) : UCataclysmSkillBar::NameForEmptySlot(Key);
		Row.HeldRow = Held ? Held->RowName : NAME_None;

		// A CHOICE IS ON ITS KEY WHEN ITS ROW IS IN THE POOL, and otherwise kept while the key shows its default
		// (the owner's Q5), shown on a line of its own under the key (ruled Q4).
		const FCataclysmSkillChoice* Chosen = Choices.FindByPredicate(
			[Key](const FCataclysmSkillChoice& Choice) { return Choice.Slot == Key; });
		Row.bChosen = Chosen && Held && Held->RowName == Chosen->SkillRow;
		if (Chosen && !Row.bChosen)
		{
			Row.KeptSkillRow = Chosen->SkillRow;
			Row.KeptText = KeptTextFor(Chosen->SkillRow);
		}
	}
}

void UCataclysmSkillAssignmentWidget::RedrawPanels()
{
	// EVERY BUTTON MADE AGAIN, as the character sheet makes its rows again: six keys and a pool of a dozen or so, made
	// on a click or a change of gear and never on a frame.
	const TSubclassOf<UCataclysmChoiceButton> ButtonClass =
		(SlotBox || PoolBox) ? ChoiceButtonClass.LoadSynchronous() : nullptr;

	if (SlotBox)
	{
		SlotBox->ClearChildren();
		SlotButtons.Reset();
		AddLine(BasicAttackLineFor(ShownBasicFrom), LineColour);
		for (const FCataclysmSkillScreenRow& Row : ShownRows)
		{
			if (UCataclysmChoiceButton* Button =
					ButtonClass ? CreateWidget<UCataclysmChoiceButton>(this, ButtonClass) : nullptr)
			{
				Button->SetPlainFace();
				Button->OnChoiceClicked.AddDynamic(this, &UCataclysmSkillAssignmentWidget::HandleSlotClicked);
				DescribeSlotButton(*Button, Row);
				SlotBox->AddChild(Button);
				SlotButtons.Add(Button);
			}
			if (!Row.KeptText.IsEmpty())
			{
				AddLine(Row.KeptText, KeptLineColour);
			}
		}
	}

	// ONE COLUMN PER SLOT, its heading and then its skills (the skills page item of 2026-12-03). The Basic column's
	// buttons choose the weapon the basic attack comes from; every other column's put a skill on the selected key.
	if (PoolBox)
	{
		PoolBox->ClearChildren();
		PoolButtons.Reset();
		for (const FCataclysmSkillScreenColumn& Column : ShownColumns)
		{
			UVerticalBox* Box = NewObject<UVerticalBox>(this);
			if (!Box)
			{
				continue;
			}
			Box->AddChild(MakeLine(ACataclysmPlayerState::SkillSlotName(Column.Slot), LineColour));
			const bool bBasic = Column.Slot == ECataclysmAbilitySlot::BasicAttack;
			for (const FCataclysmWeaponSkill& Skill : Column.Skills)
			{
				UCataclysmChoiceButton* Button =
					ButtonClass ? CreateWidget<UCataclysmChoiceButton>(this, ButtonClass) : nullptr;
				if (!Button)
				{
					continue;
				}
				Button->SetPlainFace();
				if (bBasic)
				{
					Button->OnChoiceClicked.AddDynamic(this, &UCataclysmSkillAssignmentWidget::HandleBasicClicked);
					DescribeBasicButton(*Button, Skill);
				}
				else
				{
					Button->OnChoiceClicked.AddDynamic(this, &UCataclysmSkillAssignmentWidget::HandleSkillClicked);
					Button->OnChoiceHovered.AddDynamic(this, &UCataclysmSkillAssignmentWidget::HandleSkillHovered);
					DescribePoolButton(*Button, Skill);
				}
				Box->AddChild(Button);
				PoolButtons.Add(Button);
			}
			PoolBox->AddChild(Box);
		}
	}
}

void UCataclysmSkillAssignmentWidget::AddLine(const FString& Text, const FSlateColor& Colour)
{
	if (SlotBox)
	{
		SlotBox->AddChild(MakeLine(Text, Colour));
	}
}

UTextBlock* UCataclysmSkillAssignmentWidget::MakeLine(const FString& Text, const FSlateColor& Colour)
{
	UTextBlock* Line = NewObject<UTextBlock>(this);
	Line->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Line->GetFont();
	Font.Size = LineFontSize;
	Line->SetFont(Font);
	Line->SetColorAndOpacity(Colour);
	return Line;
}

void UCataclysmSkillAssignmentWidget::WriteLabels()
{
	LastStatus = SelectedSlot == ECataclysmAbilitySlot::None
		? FString(TEXT("Click a slot, then a skill."))
		: FString::Printf(TEXT("The %s slot is selected. Click a skill to put on it."),
						  *ACataclysmPlayerState::SkillSlotName(SelectedSlot));

	if (StatusLabel)
	{
		StatusLabel->SetText(FText::FromString(LastStatus));
	}
	if (RefusalLabel)
	{
		RefusalLabel->SetText(FText::FromString(LastRefusal));
	}
	if (DescriptionLabel)
	{
		DescriptionLabel->SetText(FText::FromString(LastDescription));
	}
	if (ClearLabel)
	{
		ClearLabel->SetText(FText::FromString(ClearLabelText));
		ClearLabel->SetColorAndOpacity(FSlateColor(CanClearSelectedSlot() ? CataclysmCraftingLook::Ink()
																		  : CataclysmCraftingLook::Greyed()));
	}
	if (ClearButton)
	{
		if (!bClearBound)
		{
			UCataclysmChoiceButton::GivePlainFace(ClearButton);
			ClearButton->OnClicked.AddDynamic(this, &UCataclysmSkillAssignmentWidget::HandleClearClicked);
			bClearBound = true;
		}
		ClearButton->SetIsEnabled(CanClearSelectedSlot());
	}
}

// ---------------------------------------------------------------------------
// What a click does
// ---------------------------------------------------------------------------

bool UCataclysmSkillAssignmentWidget::SelectSlot(ECataclysmAbilitySlot Key)
{
	if (!UCataclysmWeaponSkills::IsChoosableSlot(Key))
	{
		return false;
	}
	SelectedSlot = Key;
	LastRefusal.Reset();
	RedrawPanels();
	WriteLabels();
	return true;
}

bool UCataclysmSkillAssignmentWidget::PickSkill(FName SkillRow)
{
	// CLICK A SLOT FIRST (ruled Q5): the screen's one sentence of its own.
	if (SelectedSlot == ECataclysmAbilitySlot::None)
	{
		LastRefusal = NoSlotSelectedRefusal;
		WriteLabels();
		return false;
	}
	ACataclysmPlayerState* State = ShownState();
	if (!State)
	{
		LastRefusal = TEXT("There is no character to choose a skill for.");
		WriteLabels();
		return false;
	}

	// THE PLAYER STATE DECIDES AND SAYS WHY, and the screen shows its sentence as it is (ruled Q3 and Q5). The player's
	// act, `ChooseSkill`, which writes the character record; `AssignSkill` is the load's. Issue #2763.
	FString Reason;
	if (!State->ChooseSkill(SelectedSlot, SkillRow, Reason))
	{
		LastRefusal = Reason;
		WriteLabels();
		return false;
	}
	LastRefusal.Reset();
	Refresh();
	return true;
}

bool UCataclysmSkillAssignmentWidget::PickBasicAttack(FName WeaponType)
{
	ACataclysmPlayerState* State = ShownState();
	if (!State)
	{
		LastRefusal = TEXT("There is no character to choose a basic attack for.");
		WriteLabels();
		return false;
	}

	// NO KEY NEED BE SELECTED: the basic attack has one key, and the choice is of the weapon. The player state decides
	// and says why not, as for a skill.
	FString Reason;
	if (!State->ChooseBasicAttackWeapon(WeaponType, Reason))
	{
		LastRefusal = Reason;
		WriteLabels();
		return false;
	}
	LastRefusal.Reset();
	Refresh();
	return true;
}

bool UCataclysmSkillAssignmentWidget::ClearSelectedSlot()
{
	ACataclysmPlayerState* State = ShownState();
	if (!State || !CanClearSelectedSlot())
	{
		return false;
	}
	const bool bForgot = State->ForgetSkillChoice(SelectedSlot); // The player's act, which saves. #2763.
	LastRefusal.Reset();
	Refresh();
	return bForgot;
}

bool UCataclysmSkillAssignmentWidget::CanClearSelectedSlot() const
{
	const ACataclysmPlayerState* State = ShownState();
	const ECataclysmAbilitySlot Key = SelectedSlot;
	return State && UCataclysmWeaponSkills::IsChoosableSlot(Key)
		&& State->GetSkillAssignment().ContainsByPredicate(
			[Key](const FCataclysmSkillChoice& Choice) { return Choice.Slot == Key; });
}

void UCataclysmSkillAssignmentWidget::HandleSlotClicked(FName Value)
{
	SelectSlot(KeyNamed(Value));
}

void UCataclysmSkillAssignmentWidget::HandleSkillClicked(FName Value)
{
	PickSkill(Value);
}

void UCataclysmSkillAssignmentWidget::HandleSkillHovered(FName Value)
{
	// ONLY THE DESCRIPTION MOVES, as on the passive tree: hovering is not an act, and it clears no refusal.
	const FCataclysmWeaponSkill* Skill =
		ShownPool.FindByPredicate([Value](const FCataclysmWeaponSkill& Each) { return Each.RowName == Value; });
	LastDescription = Skill ? ToolTipFor(*Skill, KeyHolding(Value), ShownState()) : FString();
	if (DescriptionLabel)
	{
		DescriptionLabel->SetText(FText::FromString(LastDescription));
	}
}

void UCataclysmSkillAssignmentWidget::HandleClearClicked()
{
	ClearSelectedSlot();
}

void UCataclysmSkillAssignmentWidget::HandleBasicClicked(FName Value)
{
	PickBasicAttack(Value);
}

// ---------------------------------------------------------------------------
// What a button says
// ---------------------------------------------------------------------------

void UCataclysmSkillAssignmentWidget::DescribeSlotButton(UCataclysmChoiceButton& Button,
														 const FCataclysmSkillScreenRow& Row) const
{
	Button.SetChoice(FName(*ACataclysmPlayerState::SkillSlotName(Row.Key)), FText::FromString(Row.AsLine()),
					 /*bInChosen=*/Row.Key == SelectedSlot, /*bInAvailable=*/true);
	const FCataclysmWeaponSkill* Held =
		ShownPool.FindByPredicate([&Row](const FCataclysmWeaponSkill& Skill) { return Skill.RowName == Row.HeldRow; });
	Button.SetToolTipText(
		FText::FromString(Held && !Row.HeldRow.IsNone() ? ToolTipFor(*Held, Row.Key, ShownState()) : FString()));
	Button.SetPicture(Held && !Row.HeldRow.IsNone() ? FCataclysmSkillPictures::PathFor(*Held) : FString());
}

void UCataclysmSkillAssignmentWidget::DescribePoolButton(UCataclysmChoiceButton& Button,
														 const FCataclysmWeaponSkill& Skill) const
{
	// CHOSEN-LOOKING WHEN IT SITS ON A KEY, so the pool says which of its skills are in use.
	const ECataclysmAbilitySlot OnKey = KeyHolding(Skill.RowName);
	// AND ITS LEVEL, "Molten Cleave, level 3", for a skill that levels: every pool skill but the basic attack. Issue
	// #2764. On the label and not the tool tip, whose lines describe the skill and its cost (#2804).
	FString Label = SkillScreenName(Skill);
	const ACataclysmPlayerState* Holder = ShownState();
	if (Holder && UCataclysmWeaponSkills::DesignedSlotOf(Skill) != ECataclysmAbilitySlot::BasicAttack)
	{
		Label += FString::Printf(TEXT(", level %d"), Holder->SkillLevelOf(Skill.RowName));
	}
	// AND "NOT BUILT YET" ON A SKILL THAT DOES NOTHING WHEN PRESSED (issue #837 slice 2, the owner's Q2 of 2026-11-24):
	// it stays in the pool and can still be chosen, and the player can see before choosing it that it does nothing.
	if (!UCataclysmWeaponSkills::IsBuilt(Skill))
	{
		Label += NotBuiltYetMark;
	}
	Button.SetChoice(Skill.RowName, FText::FromString(Label),
					 /*bInChosen=*/OnKey != ECataclysmAbilitySlot::None, /*bInAvailable=*/true);
	Button.SetToolTipText(FText::FromString(ToolTipFor(Skill, OnKey, Holder)));
	Button.SetPicture(FCataclysmSkillPictures::PathFor(Skill));
}

void UCataclysmSkillAssignmentWidget::DescribeBasicButton(UCataclysmChoiceButton& Button,
															  const FCataclysmWeaponSkill& Basic) const
{
	// THE WEAPON'S NAME FIRST, because every basic attack is called "Basic Attack": "Crossbow: Basic Attack, in use".
	const bool bInUse = Basic.WeaponType.Equals(ShownBasicFrom, ESearchCase::IgnoreCase);
	const FString Label = FString::Printf(TEXT("%s: %s%s"), *Basic.WeaponType, *SkillScreenName(Basic),
										  bInUse ? TEXT(", in use") : TEXT(""));
	Button.SetChoice(FName(*Basic.WeaponType), FText::FromString(Label), /*bInChosen=*/bInUse, /*bInAvailable=*/true);
	Button.SetToolTipText(FText::FromString(ToolTipFor(Basic, ECataclysmAbilitySlot::None, ShownState())));
	Button.SetPicture(FCataclysmSkillPictures::PathFor(Basic));
}

void UCataclysmSkillAssignmentWidget::DescribeButtonForTests(UCataclysmChoiceButton& Button, FName Value,
															 bool bIsSlot)
{
	if (bIsSlot)
	{
		const ECataclysmAbilitySlot Key = KeyNamed(Value);
		if (const FCataclysmSkillScreenRow* Row = ShownRows.FindByPredicate(
				[Key](const FCataclysmSkillScreenRow& Each) { return Each.Key == Key; }))
		{
			DescribeSlotButton(Button, *Row);
		}
		return;
	}
	if (const FCataclysmWeaponSkill* Skill =
			ShownPool.FindByPredicate([Value](const FCataclysmWeaponSkill& Each) { return Each.RowName == Value; }))
	{
		DescribePoolButton(Button, *Skill);
		return;
	}
	// A BASIC ATTACK, BY ITS WEAPON TYPE: the Basic column's buttons carry the type, and a basic attack has no row.
	const FCataclysmSkillScreenColumn* Basic = ShownColumns.FindByPredicate(
		[](const FCataclysmSkillScreenColumn& Each) { return Each.Slot == ECataclysmAbilitySlot::BasicAttack; });
	const FCataclysmWeaponSkill* Held = Basic ? Basic->Skills.FindByPredicate([Value](const FCataclysmWeaponSkill& Each)
		{ return Each.WeaponType.Equals(Value.ToString(), ESearchCase::IgnoreCase); }) : nullptr;
	if (Held)
	{
		DescribeBasicButton(Button, *Held);
	}
}

FString UCataclysmSkillAssignmentWidget::ToolTipFor(const FCataclysmWeaponSkill& Skill, ECataclysmAbilitySlot OnKey)
{
	return ToolTipFor(Skill, OnKey, /*Holder=*/nullptr);
}

FString UCataclysmSkillAssignmentWidget::ToolTipFor(const FCataclysmWeaponSkill& Skill, ECataclysmAbilitySlot OnKey,
													const ACataclysmPlayerState* Holder)
{
	// Ruled Q7 had no numbers here, because a skill's numbers would put the designed slot's fallback in a second place,
	// which `CataclysmWeaponSkills.cpp` warns against; issue #2804 states the cost read through the press's own functions
	// instead, which makes no second copy.
	TArray<FString> Lines;
	Lines.Add(SkillScreenName(Skill));
	const ECataclysmAbilitySlot Designed = UCataclysmWeaponSkills::DesignedSlotOf(Skill);
	FString MadeFor = FString::Printf(TEXT("Made for the %s slot"), *ACataclysmPlayerState::SkillSlotName(Designed));
	if (OnKey != ECataclysmAbilitySlot::None && OnKey != Designed)
	{
		MadeFor += FString::Printf(TEXT(", on the %s key"), *ACataclysmPlayerState::SkillSlotName(OnKey));
	}
	Lines.Add(MadeFor);
	Lines.Add(FString::Printf(TEXT("%s%s%s"), *Skill.WeaponType, SkillScreenDot, *Skill.DamageType));
	// THE COST ABOVE THE DESCRIPTION, as the skill bar's pop-up puts it. Issue #2804. None with no holder.
	const FString Cost = CostLineFor(Skill, Holder);
	if (!Cost.IsEmpty())
	{
		Lines.Add(Cost);
	}
	// AND THE AILMENTS IT LAYS UNDER THE COST, as the skill bar's pop-up puts them.
	const FString Ailments = AilmentLineFor(Skill, Holder);
	if (!Ailments.IsEmpty())
	{
		Lines.Add(Ailments);
	}
	Lines.Add(Skill.Description);
	// AND THE TAGS LAST, as the holder's worn gear changes them, which is what the skill bar's pop-up shows once it is used.
	const UCataclysmAbilitySystemComponent* Abilities =
		Holder ? Cast<const UCataclysmAbilitySystemComponent>(Holder->GetAbilitySystemComponent()) : nullptr;
	const FString Tags = FCataclysmTagWords::LineFor(
		Abilities ? UCataclysmStatPipeline::EffectiveSkillTags(Skill.Tags, Abilities->GetSkillTagChanges()) : Skill.Tags);
	if (!Tags.IsEmpty())
	{
		Lines.Add(Tags);
	}
	return FString::Join(Lines, TEXT("\n"));
}

namespace
{
	/** `Skill` made for its tooltip as `Holder` would cast it, or null when `Holder` has no ability system. */
	UCataclysmSkillTemplate* AsHolderWouldCastIt(const FCataclysmWeaponSkill& Skill, const ACataclysmPlayerState* Holder)
	{
		const UAbilitySystemComponent* Abilities = Holder ? Holder->GetAbilitySystemComponent() : nullptr;
		const TSubclassOf<UCataclysmGameplayAbility> Shape = UCataclysmWeaponSkills::TemplateFor(Skill.Shape);
		UCataclysmSkillTemplate* Priced = Abilities && Shape
			? NewObject<UCataclysmSkillTemplate>(GetTransientPackage(), Shape.Get())
			: nullptr;
		if (!Priced)
		{
			return nullptr;
		}
		UCataclysmWeaponSkills::StampOnto(*Priced, Skill);
		// PRICED WITH THE TAGS THE HOLDER'S WORN TAG ROWS GIVE IT, as the skill it casts is. Ruled by the owner 2026-12-09.
		if (const UCataclysmAbilitySystemComponent* Cataclysm = Cast<const UCataclysmAbilitySystemComponent>(Abilities))
		{
			Priced->ApplySkillTagChanges(Cataclysm->GetSkillTagChanges());
		}
		Priced->PreviewSkillLevel = FMath::Max(1, Holder->SkillLevelOf(Skill.RowName));
		return Priced;
	}
}

FString UCataclysmSkillAssignmentWidget::AilmentLineFor(const FCataclysmWeaponSkill& Skill,
														const ACataclysmPlayerState* Holder)
{
	const UCataclysmSkillTemplate* const Laying = AsHolderWouldCastIt(Skill, Holder);
	return Laying ? UCataclysmSkillBar::AilmentLineFor(*Laying, Holder->GetAbilitySystemComponent()) : FString();
}

FString UCataclysmSkillAssignmentWidget::CostLineFor(const FCataclysmWeaponSkill& Skill,
													 const ACataclysmPlayerState* Holder)
{
	const UAbilitySystemComponent* Abilities = Holder ? Holder->GetAbilitySystemComponent() : nullptr;
	UCataclysmSkillTemplate* const Priced = AsHolderWouldCastIt(Skill, Holder);
	if (!Priced)
	{
		return FString();
	}

	FCataclysmSkillBarSlot Box;
	Box.bFilled = true;
	Box.FervourCost = Priced->FervourCostFor(Abilities);
	Box.FervourPaidFromHealth = Priced->FervourShortfallPaidFromHealth(Abilities, Box.FervourCost);
	Box.ManaCost = Priced->ManaCostFor(Abilities);
	Box.bCostPaidFromHealth =
		UCataclysmGameplayAbility::CostPool(Abilities) == UCataclysmVitalAttributeSet::GetHealthAttribute();
	Box.HealthCostPercent = Priced->ManaCostPaidAsHealthPercent(Abilities);
	// EVERY FIGURE IS ASKED WITH THE HOLDER'S ABILITY SYSTEM HANDED IN: `Priced` has no holder, so a function that asks the
	// skill for its own answers wrongly, and one that asks through the engine stops the game while a call stack is written.
	Box.CooldownLength = UCataclysmSkillBar::CooldownLengthFor(*Priced, Abilities);
	Box.AuraReserves = UCataclysmSkillBar::AuraReserveFor(*Priced, Abilities);
	// AND A SKILL WITH NO COOLDOWN SHOWS ITS USE TIME, a Heavy since 2026-12-16, by the skill bar's own function, so the
	// screen and the bar state one figure.
	Box.UseTimeSeconds = UCataclysmSkillBar::UseTimeSecondsFor(*Priced, Abilities, Box.CooldownLength);
	const APawn* Body = Holder->GetPawn();
	if (Body)
	{
		UCataclysmSkillBar::StateWhatEachReserves(Box, Priced, Body);
	}
	return UCataclysmSkillBar::CostLineFor(Box);
}

FString UCataclysmSkillAssignmentWidget::KeptTextFor(FName SkillRow)
{
	// FROM THE TABLE, because a kept choice's weapon is off and so it is not in the pool. Its row's own name, weapon
	// type and damage type: the row reader that makes a pool entry is private to `CataclysmWeaponSkills.cpp`.
	const UDataTable* Table = UCataclysmWeaponSkills::LoadGeneratedTable();
	const FCataclysmWeaponSkillRow* Found =
		Table ? Table->FindRow<FCataclysmWeaponSkillRow>(SkillRow, TEXT(""), /*bWarnIfRowMissing=*/false) : nullptr;
	if (!Found || Found->SkillName.IsEmpty())
	{
		return FString::Printf(TEXT("Kept: %s. It returns when its weapon is worn."), *SkillRow.ToString());
	}
	return FString::Printf(TEXT("Kept: %s (%s%s%s). It returns when that weapon is worn."), *Found->SkillName,
						   *Found->WeaponType, SkillScreenDot, *Found->DamageType);
}

// ---------------------------------------------------------------------------
// Looking things up in the model, never in the buttons
// ---------------------------------------------------------------------------

ECataclysmAbilitySlot UCataclysmSkillAssignmentWidget::KeyHolding(FName SkillRow) const
{
	const FCataclysmSkillScreenRow* Row = SkillRow.IsNone() ? nullptr : ShownRows.FindByPredicate(
		[SkillRow](const FCataclysmSkillScreenRow& Each) { return Each.HeldRow == SkillRow; });
	return Row ? Row->Key : ECataclysmAbilitySlot::None;
}

ECataclysmAbilitySlot UCataclysmSkillAssignmentWidget::KeyNamed(FName Value)
{
	for (const ECataclysmAbilitySlot Key : UCataclysmSkillBar::SlotsShown())
	{
		if (FName(*ACataclysmPlayerState::SkillSlotName(Key)) == Value)
		{
			return Key;
		}
	}
	return ECataclysmAbilitySlot::None;
}

void UCataclysmSkillAssignmentWidget::SetPlayerStateForTests(ACataclysmPlayerState* State)
{
	PlayerStateForTests = State;
}
