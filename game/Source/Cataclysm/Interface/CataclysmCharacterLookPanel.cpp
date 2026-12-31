// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmCharacterLookPanel.h"

#include "Blueprint/WidgetTree.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Character/CataclysmFigureStage.h"
#include "Components/Border.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/ScaleBox.h"
#include "Components/ScaleBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/Slider.h"
#include "Components/TextBlock.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/WrapBox.h"
#include "Engine/Texture2D.h"
#include "Interface/CataclysmFrontEndLook.h"
#include "Misc/PackageName.h"
#include "Styling/SlateTypes.h"

/**
 * How the panel looks. A NAMED NAMESPACE AND NOT AN ANONYMOUS ONE: the module is built as a unity build
 * (`tools/tests/test_no_two_files_share_an_anonymous_helper.py`). THE HEIGHTS TOGETHER ARE ABOUT 900 of the 1024 units a screen 1080
 * high leaves between the panel's margins, so that nothing scrolls; where the interface's size is set larger the whole panel shrinks
 * to fit (`UScaleBox`). Every figure is a look, and a judgement.
 */
namespace CataclysmLookPanelLook
{
	// WHAT IT SHARES WITH THE SCREENS IT STANDS IN.
	using CataclysmFrontEndLook::ButtonHeightPx;
	using CataclysmFrontEndLook::CellGapPx;
	using CataclysmFrontEndLook::PartGapPx;
	using CataclysmFrontEndLook::SmallPoints;
	using CataclysmFrontEndLook::WordPoints;

	/**
	 * A small picture: nine of them and the gaps between fit the panel's width. Eight of 69 stood here until a man had 16 faces:
	 * with 35 hairstyles in five rows his panel was 1084 units high, more than a screen 1080 high has (2026-12-31). Nine a row are
	 * four rows of hairstyles and two of faces, all of them seen at once.
	 */
	constexpr float PicturePx = 60.0f;

	/** A swatch: twelve of them and the gaps between make the panel's width. */
	constexpr float SwatchWidthPx = 44.0f;
	constexpr float SwatchHeightPx = 36.0f;

	constexpr float SliderRowPx = 34.0f;
	constexpr float SliderNamePx = 124.0f;
	constexpr float SliderEndPx = 48.0f;
	constexpr float SliderBarPx = 4.0f;

	/** Draws a cell as chosen or not: a gold frame, and gold words where it has words. */
	void Draw(UCataclysmLookCell& Cell, bool bChosen)
	{
		namespace Look = CataclysmFrontEndLook;
		Cell.bDrawnChosen = bChosen;
		// A SWATCH KEEPS A DARK RING BETWEEN ITS COLOUR AND THE GOLD, which blond hair would swallow otherwise.
		const FMargin Padding = Cell.bSwatch ? FMargin(5.0f) : Cell.bPicture || Cell.Words == nullptr ? FMargin(3.0f) : FMargin(10.0f, 4.0f);
		Cell.SetStyle(Look::Cell(Look::Lift(), Look::PlainHover(), bChosen, Padding));
		if (Cell.Words)
		{
			Cell.Words->SetColorAndOpacity(FSlateColor(bChosen ? Look::Chosen() : Look::Ink()));
		}
	}

	bool ShowsTheFace(ECataclysmLookGroup Group)
	{
		return Group != ECataclysmLookGroup::Sex;
	}
}

void UCataclysmLookCell::Press()
{
	if (WhenPressed)
	{
		WhenPressed(Group, Choice);
	}
}

// ---------------------------------------------------------------------------
// The look
// ---------------------------------------------------------------------------

void UCataclysmCharacterLookPanel::UseStage(ACataclysmFigureStage* InStage)
{
	Stage = InStage;
	if (InStage)
	{
		InStage->Show(Look);
	}
}

void UCataclysmCharacterLookPanel::SetLook(const FCataclysmCharacterLook& InLook)
{
	Look = InLook.Allowed();
	BeardOfTheMan = Look.Beard;
	bChangedSex = false;
	if (ACataclysmFigureStage* On = Stage.Get())
	{
		On->Show(Look);
	}
	ShowOnThePanel();
}

void UCataclysmCharacterLookPanel::Take(const FCataclysmCharacterLook& Next, bool bFace)
{
	Look = Next.Allowed();
	if (ACataclysmFigureStage* On = Stage.Get())
	{
		On->Show(Look);
		// WHAT WAS CHOSEN IS WHAT IS SEEN: the face near for a choice about it, the whole figure for one about the body.
		if (bFace)
		{
			On->ShowTheFace();
		}
		else
		{
			On->ShowTheWholeFigure();
		}
	}
	ShowOnThePanel();
}

TConstArrayView<FCataclysmLookChoice> UCataclysmCharacterLookPanel::Offered(ECataclysmLookGroup Group) const
{
	// THE SEXES ARE NO LIST OF THE LOOK'S: two names, and the words for them.
	static const FCataclysmLookChoice Sexes[] = {{TEXT("Man"), TEXT("Man")}, {TEXT("Woman"), TEXT("Woman")}};
	switch (Group)
	{
	case ECataclysmLookGroup::Sex:
		return MakeArrayView(Sexes);
	case ECataclysmLookGroup::Face:
		return CataclysmCharacterLook::Faces(Look.IsWoman());
	case ECataclysmLookGroup::Hair:
		return CataclysmCharacterLook::Hairstyles();
	case ECataclysmLookGroup::Beard:
		return Look.IsWoman() ? TConstArrayView<FCataclysmLookChoice>() : CataclysmCharacterLook::Beards();
	case ECataclysmLookGroup::HairColour:
		return CataclysmCharacterLook::HairColours();
	case ECataclysmLookGroup::SkinTone:
		return CataclysmCharacterLook::SkinTones();
	case ECataclysmLookGroup::EyeColour:
		return CataclysmCharacterLook::EyeColours();
	}
	return TConstArrayView<FCataclysmLookChoice>();
}

FName UCataclysmCharacterLookPanel::Chosen(ECataclysmLookGroup Group) const
{
	switch (Group)
	{
	case ECataclysmLookGroup::Sex:
		return Look.Sex;
	case ECataclysmLookGroup::Face:
		return Look.Face;
	case ECataclysmLookGroup::Hair:
		return Look.Hair;
	case ECataclysmLookGroup::Beard:
		return Look.Beard;
	case ECataclysmLookGroup::HairColour:
		return Look.HairColour;
	case ECataclysmLookGroup::SkinTone:
		return Look.SkinTone;
	case ECataclysmLookGroup::EyeColour:
		return Look.EyeColour;
	}
	return NAME_None;
}

FString UCataclysmCharacterLookPanel::ChosenWord(ECataclysmLookGroup Group) const
{
	const FCataclysmLookChoice* Found = CataclysmCharacterLook::Find(Offered(Group), Chosen(Group));
	return Found ? FString(Found->Shown) : FString();
}

bool UCataclysmCharacterLookPanel::Choose(ECataclysmLookGroup Group, FName Name)
{
	if (!CataclysmCharacterLook::Find(Offered(Group), Name))
	{
		return false;
	}
	FCataclysmCharacterLook Next = Look;
	switch (Group)
	{
	case ECataclysmLookGroup::Sex:
	{
		const bool bWas = Look.IsWoman();
		const bool bWoman = Name == CataclysmCharacterLook::Woman;
		if (bWas == bWoman)
		{
			break;
		}
		Next = Look.AsSex(bWoman);
		if (Look.Hair == CataclysmCharacterLook::DefaultHair(bWas))
		{
			Next.Hair = CataclysmCharacterLook::DefaultHair(bWoman);
		}
		if (bWoman)
		{
			BeardOfTheMan = Look.Beard;
		}
		else
		{
			Next.Beard = BeardOfTheMan;
		}
		// THERE AND BACK IS NO CHANGE: what this sex was given at the last switch and has not been changed since goes back to what it was
		// then. Without it a hairstyle becomes the other sex's usual one, and a height at the end of its slider is cut to the nearer one.
		if (bChangedSex)
		{
			if (Look.Hair == AfterTheSwitch.Hair)
			{
				Next.Hair = BeforeTheSwitch.Hair;
			}
			if (Look.HeightCm == AfterTheSwitch.HeightCm)
			{
				Next.HeightCm = BeforeTheSwitch.HeightCm;
			}
		}
		BeforeTheSwitch = Look;
		AfterTheSwitch = Next.Allowed();
		bChangedSex = true;
		break;
	}
	case ECataclysmLookGroup::Face:
		Next.Face = Name;
		break;
	case ECataclysmLookGroup::Hair:
		Next.Hair = Name;
		break;
	case ECataclysmLookGroup::Beard:
		Next.Beard = Name;
		break;
	case ECataclysmLookGroup::HairColour:
		Next.HairColour = Name;
		break;
	case ECataclysmLookGroup::SkinTone:
		Next.SkinTone = Name;
		break;
	case ECataclysmLookGroup::EyeColour:
		Next.EyeColour = Name;
		break;
	}
	Take(Next, CataclysmLookPanelLook::ShowsTheFace(Group));
	return true;
}

void UCataclysmCharacterLookPanel::SetHeightCm(int32 HeightCm)
{
	FCataclysmCharacterLook Next = Look;
	Next.HeightCm = HeightCm;
	Take(Next, /*bFace=*/false);
}

void UCataclysmCharacterLookPanel::SetWeight(float Weight)
{
	FCataclysmCharacterLook Next = Look;
	Next.Weight = Weight;
	Take(Next, /*bFace=*/false);
}

void UCataclysmCharacterLookPanel::SetMuscle(float Muscle)
{
	FCataclysmCharacterLook Next = Look;
	Next.Muscle = Muscle;
	Take(Next, /*bFace=*/false);
}

FString UCataclysmCharacterLookPanel::PictureOf(ECataclysmLookGroup Group, FName Name)
{
	const TCHAR* Kind = Group == ECataclysmLookGroup::Hair	  ? TEXT("Hair")
						: Group == ECataclysmLookGroup::Beard ? TEXT("Beard")
						: Group == ECataclysmLookGroup::Face  ? TEXT("Face")
															  : nullptr;
	return Kind ? FString::Printf(TEXT("/Game/PlayerBodies/Pictures/T_%s_%s"), Kind, *Name.ToString()) : FString();
}

FString UCataclysmCharacterLookPanel::HeightWords(int32 HeightCm)
{
	return FString::Printf(TEXT("%d cm"), HeightCm);
}

// ---------------------------------------------------------------------------
// The widgets
// ---------------------------------------------------------------------------

void UCataclysmCharacterLookPanel::HandleHeightChanged(float Value)
{
	// THE PANEL SETTING A SLIDER IS NOT THE PLAYER MOVING IT: `USlider::SetValue` calls this too.
	if (!bShowing)
	{
		SetHeightCm(FMath::RoundToInt(Value));
	}
}

void UCataclysmCharacterLookPanel::HandleWeightChanged(float Value)
{
	if (!bShowing)
	{
		SetWeight(Value);
	}
}

void UCataclysmCharacterLookPanel::HandleMuscleChanged(float Value)
{
	if (!bShowing)
	{
		SetMuscle(Value);
	}
}

UCataclysmLookCell* UCataclysmCharacterLookPanel::CellOf(ECataclysmLookGroup Group, FName Name) const
{
	for (UCataclysmLookCell* Cell : AllCells)
	{
		if (Cell && Cell->Group == Group && Cell->Choice == Name)
		{
			return Cell;
		}
	}
	return nullptr;
}

bool UCataclysmCharacterLookPanel::BeardsAreShown() const
{
	return BeardPart && BeardPart->GetVisibility() != ESlateVisibility::Collapsed;
}

void UCataclysmCharacterLookPanel::ShowOnThePanel()
{
	if (!HeightSlider)
	{
		return;
	}
	TGuardValue<bool> Showing(bShowing, true);

	// A SLIDER BEING DRAGGED IS LEFT WHERE THE HAND HAS IT: it is set only when it says something else than the look does.
	const bool bWoman = Look.IsWoman();
	HeightSlider->SetMinValue(static_cast<float>(CataclysmCharacterLook::LeastHeightCm(bWoman)));
	HeightSlider->SetMaxValue(static_cast<float>(CataclysmCharacterLook::MostHeightCm(bWoman)));
	if (FMath::RoundToInt(HeightSlider->GetValue()) != Look.HeightCm)
	{
		HeightSlider->SetValue(static_cast<float>(Look.HeightCm));
	}
	for (const TPair<USlider*, float>& Each : {TPair<USlider*, float>(WeightSlider, Look.Weight), TPair<USlider*, float>(MuscleSlider, Look.Muscle)})
	{
		if (!FMath::IsNearlyEqual(Each.Key->GetValue(), Each.Value, 1.0e-4f))
		{
			Each.Key->SetValue(Each.Value);
		}
	}
	HeightValue->SetText(FText::FromString(HeightWords(Look.HeightCm)));

	// THE FACES' BUTTONS ARE THIS SEX'S FACES, each with its picture. A button this sex has no face for is hidden and cannot be
	// pressed: there are sixteen men and thirteen women.
	const TConstArrayView<FCataclysmLookChoice> Faces = Offered(ECataclysmLookGroup::Face);
	for (int32 Number = 0; Number < FaceCells.Num(); ++Number)
	{
		UCataclysmLookCell* Cell = FaceCells[Number];
		const bool bOffered = Faces.IsValidIndex(Number);
		Cell->Room->SetVisibility(bOffered ? ESlateVisibility::Visible : ESlateVisibility::Collapsed);
		if (!bOffered)
		{
			AllCells.Remove(Cell);
			Cell->Choice = NAME_None;
			continue;
		}
		AllCells.AddUnique(Cell);
		if (Cell->Choice != FName(Faces[Number].Name))
		{
			Cell->Choice = FName(Faces[Number].Name);
			ShowTheFaceOn(*Cell, Faces[Number]);
		}
	}
	for (UCataclysmLookCell* Cell : AllCells)
	{
		CataclysmLookPanelLook::Draw(*Cell, Cell->Choice == Chosen(Cell->Group));
	}
	for (const TPair<uint8, TObjectPtr<UTextBlock>>& Each : ChosenWords)
	{
		Each.Value->SetText(FText::FromString(ChosenWord(static_cast<ECataclysmLookGroup>(Each.Key))));
	}
	BeardPart->SetVisibility(bWoman ? ESlateVisibility::Collapsed : ESlateVisibility::SelfHitTestInvisible);
}

UTextBlock* UCataclysmCharacterLookPanel::AddWords(const FString& Text, float Points, const FLinearColor& Colour)
{
	return CataclysmFrontEndLook::AddWords(*WidgetTree, Text, Points, Colour);
}

USlider* UCataclysmCharacterLookPanel::AddSlider(UVerticalBox* Column, const FString& Name, const FString& Low, const FString& High,
												 float Least, float Most, float Step, UTextBlock*& OutValue)
{
	namespace Mine = CataclysmLookPanelLook;
	namespace Look = CataclysmFrontEndLook;

	USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>();
	Height->SetHeightOverride(Mine::SliderRowPx);
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Height->SetContent(Row);

	// THE NAME, and the value beside it where the slider has one in words.
	USizeBox* NameBox = WidgetTree->ConstructWidget<USizeBox>();
	NameBox->SetWidthOverride(Mine::SliderNamePx);
	UHorizontalBox* NameRow = WidgetTree->ConstructWidget<UHorizontalBox>();
	NameRow->AddChildToHorizontalBox(AddWords(Name, Mine::WordPoints, Look::Grey()));
	OutValue = AddWords(FString(), Mine::WordPoints, Look::Ink());
	NameRow->AddChildToHorizontalBox(OutValue)->SetPadding(FMargin(8.0f, 0.0f, 0.0f, 0.0f));
	NameBox->SetContent(NameRow);
	Row->AddChildToHorizontalBox(NameBox)->SetVerticalAlignment(VAlign_Center);

	const auto AddEnd = [this, Row](const FString& Word, ETextJustify::Type Side)
	{
		USizeBox* End = WidgetTree->ConstructWidget<USizeBox>();
		End->SetWidthOverride(Mine::SliderEndPx);
		UTextBlock* Words = AddWords(Word, Mine::SmallPoints, Look::Grey());
		Words->SetJustification(Side);
		End->SetContent(Words);
		Row->AddChildToHorizontalBox(End)->SetVerticalAlignment(VAlign_Center);
	};
	AddEnd(Low, ETextJustify::Right);

	USlider* Slider = WidgetTree->ConstructWidget<USlider>();
	Slider->SetMinValue(Least);
	Slider->SetMaxValue(Most);
	Slider->SetStepSize(Step);
	// THE ARROW KEYS MOVE IT AT ONCE: by the engine's default Enter must take hold of a slider first.
	Slider->RequiresControllerLock = false;
	const FSlateRoundedBoxBrush Bar(FSlateColor(Look::Edge()), 2.0f);
	const FSlateRoundedBoxBrush Thumb(FSlateColor(Look::Material()), 3.0f, FVector2D(12.0, 22.0));
	const FSlateRoundedBoxBrush ThumbHeld(FSlateColor(Look::Chosen()), 3.0f, FVector2D(12.0, 22.0));
	FSliderStyle Style;
	Style.SetNormalBarImage(Bar).SetHoveredBarImage(Bar).SetDisabledBarImage(Bar);
	Style.SetNormalThumbImage(Thumb).SetHoveredThumbImage(ThumbHeld).SetDisabledThumbImage(Thumb);
	Style.SetBarThickness(Mine::SliderBarPx);
	Slider->SetWidgetStyle(Style);
	Slider->SetSliderBarColor(FLinearColor::White);
	Slider->SetSliderHandleColor(FLinearColor::White);
	UHorizontalBoxSlot* SliderSlot = Row->AddChildToHorizontalBox(Slider);
	SliderSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
	SliderSlot->SetVerticalAlignment(VAlign_Center);
	SliderSlot->SetPadding(FMargin(10.0f, 0.0f));
	AddEnd(High, ETextJustify::Left);

	Column->AddChildToVerticalBox(Height)->SetHorizontalAlignment(HAlign_Fill);
	return Slider;
}

UCataclysmLookCell* UCataclysmCharacterLookPanel::NewCell(ECataclysmLookGroup Group, FName Name)
{
	UCataclysmLookCell* Cell = WidgetTree->ConstructWidget<UCataclysmLookCell>();
	Cell->Group = Group;
	Cell->Choice = Name;
	Cell->WhenPressed = [WeakThis = TWeakObjectPtr<UCataclysmCharacterLookPanel>(this)](ECataclysmLookGroup Of, FName Picked)
	{
		if (UCataclysmCharacterLookPanel* Panel = WeakThis.Get())
		{
			Panel->Choose(Of, Picked);
		}
	};
	Cell->OnClicked.AddDynamic(Cell, &UCataclysmLookCell::Press);
	return Cell;
}

void UCataclysmCharacterLookPanel::AddFaces(UVerticalBox* Column)
{
	namespace Mine = CataclysmLookPanelLook;

	UWrapBox* List = WidgetTree->ConstructWidget<UWrapBox>();
	List->SetExplicitWrapSize(true);
	List->SetWrapSize(Width);
	List->SetInnerSlotPadding(FVector2D(Mine::CellGapPx, Mine::CellGapPx));

	// AS MANY BUTTONS AS THE SEX WITH MORE FACES HAS, each in a picture's room whether this machine has the pictures or not, so
	// that the rows stand the same with them and without. `ShowOnThePanel` gives each its face.
	const int32 Most = FMath::Max(CataclysmCharacterLook::Faces(false).Num(), CataclysmCharacterLook::Faces(true).Num());
	for (int32 Number = 0; Number < Most; ++Number)
	{
		UCataclysmLookCell* Cell = NewCell(ECataclysmLookGroup::Face, NAME_None);
		Cell->Words = AddWords(FString(), Mine::WordPoints, CataclysmFrontEndLook::Ink());
		Cell->Words->SetJustification(ETextJustify::Center);
		Cell->Picture = WidgetTree->ConstructWidget<UImage>();
		Cell->Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
		USizeBox* Room = WidgetTree->ConstructWidget<USizeBox>();
		Room->SetWidthOverride(Mine::PicturePx);
		Room->SetHeightOverride(Mine::PicturePx);
		Room->SetContent(Cell);
		Cell->Room = Room;
		List->AddChildToWrapBox(Room);
		FaceCells.Add(Cell);
	}
	Column->AddChildToVerticalBox(List);
}

void UCataclysmCharacterLookPanel::ShowTheFaceOn(UCataclysmLookCell& Cell, const FCataclysmLookChoice& Face)
{
	// ITS PICTURE, where this machine has one (git ignores them); the face's number where it has none.
	UTexture2D* Texture = nullptr;
	const FString Picture = PictureOf(ECataclysmLookGroup::Face, Cell.Choice);
	if (FPackageName::DoesPackageExist(Picture))
	{
		Texture = LoadObject<UTexture2D>(nullptr, *(Picture + TEXT(".") + FPackageName::GetShortName(Picture)));
	}
	Cell.bPicture = Texture != nullptr;
	Cell.Words->SetText(FText::FromString(Face.Shown));
	if (Texture)
	{
		Cell.Picture->SetBrushFromTexture(Texture);
	}
	UButtonSlot* Inside = Cast<UButtonSlot>(Cell.SetContent(Texture ? static_cast<UWidget*>(Cell.Picture) : static_cast<UWidget*>(Cell.Words)));
	Inside->SetPadding(FMargin(0.0f));
	Inside->SetHorizontalAlignment(Texture ? HAlign_Fill : HAlign_Center);
	Inside->SetVerticalAlignment(Texture ? VAlign_Fill : VAlign_Center);
	Cell.SetToolTipText(FText::FromString(FString::Printf(TEXT("Face %s"), Face.Shown)));
}

UCataclysmLookCell* UCataclysmCharacterLookPanel::AddCell(ECataclysmLookGroup Group, const FCataclysmLookChoice& Choice)
{
	namespace Mine = CataclysmLookPanelLook;
	namespace Look = CataclysmFrontEndLook;

	UCataclysmLookCell* Cell = NewCell(Group, FName(Choice.Name));
	AllCells.Add(Cell);

	if (Choice.Swatch.A > 0)
	{
		// THE COLOUR LIES INSIDE THE BUTTON, not on its face: a colour that lights up under the cursor is another colour.
		Cell->bSwatch = true;
		UBorder* Colour = WidgetTree->ConstructWidget<UBorder>();
		Colour->SetBrush(FSlateRoundedBoxBrush(FSlateColor(FLinearColor(Choice.Swatch)), 2.0f));
		Colour->SetVisibility(ESlateVisibility::HitTestInvisible);
		UButtonSlot* Inside = Cast<UButtonSlot>(Cell->SetContent(Colour));
		Inside->SetPadding(FMargin(0.0f));
		Inside->SetHorizontalAlignment(HAlign_Fill);
		Inside->SetVerticalAlignment(VAlign_Fill);
		Cell->SetToolTipText(FText::FromString(Choice.Shown));
		return Cell;
	}

	const FString Picture = PictureOf(Group, Cell->Choice);
	if (!Picture.IsEmpty() && FPackageName::DoesPackageExist(Picture))
	{
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *(Picture + TEXT(".") + FPackageName::GetShortName(Picture))))
		{
			Cell->bPicture = true;
			UImage* Image = WidgetTree->ConstructWidget<UImage>();
			Image->SetBrushFromTexture(Texture);
			Image->SetVisibility(ESlateVisibility::HitTestInvisible);
			UButtonSlot* Inside = Cast<UButtonSlot>(Cell->SetContent(Image));
			Inside->SetPadding(FMargin(0.0f));
			Inside->SetHorizontalAlignment(HAlign_Fill);
			Inside->SetVerticalAlignment(VAlign_Fill);
			Cell->SetToolTipText(FText::FromString(Choice.Shown));
			return Cell;
		}
	}

	Cell->Words = AddWords(Choice.Shown, Mine::WordPoints, Look::Ink());
	Cell->Words->SetJustification(ETextJustify::Center);
	UButtonSlot* Inside = Cast<UButtonSlot>(Cell->SetContent(Cell->Words));
	Inside->SetPadding(FMargin(0.0f));
	Inside->SetHorizontalAlignment(HAlign_Center);
	Inside->SetVerticalAlignment(VAlign_Center);
	return Cell;
}

void UCataclysmCharacterLookPanel::AddList(UVerticalBox* Column, ECataclysmLookGroup Group)
{
	namespace Mine = CataclysmLookPanelLook;

	UWrapBox* List = WidgetTree->ConstructWidget<UWrapBox>();
	List->SetExplicitWrapSize(true);
	List->SetWrapSize(Width);
	List->SetInnerSlotPadding(FVector2D(Mine::CellGapPx, Mine::CellGapPx));

	TArray<UCataclysmLookCell*> Made;
	bool bAnyPicture = false;
	for (const FCataclysmLookChoice& Each : Offered(Group))
	{
		UCataclysmLookCell* Cell = Made.Add_GetRef(AddCell(Group, Each));
		bAnyPicture |= Cell->bPicture;
	}
	for (UCataclysmLookCell* Cell : Made)
	{
		if (!Cell->bSwatch && !bAnyPicture)
		{
			List->AddChildToWrapBox(Cell);
			continue;
		}
		USizeBox* Room = WidgetTree->ConstructWidget<USizeBox>();
		Room->SetWidthOverride(Cell->bSwatch ? Mine::SwatchWidthPx : Mine::PicturePx);
		Room->SetHeightOverride(Cell->bSwatch ? Mine::SwatchHeightPx : Mine::PicturePx);
		Room->SetContent(Cell);
		List->AddChildToWrapBox(Room);
		if (Cell->Words)
		{
			// A WORD AMONG PICTURES, "Bald" for one: small, and in as many lines as it needs.
			Cell->Words->SetFontSize(Mine::SmallPoints);
			Cell->Words->SetAutoWrapText(true);
		}
	}
	Column->AddChildToVerticalBox(List);
}

void UCataclysmCharacterLookPanel::AddRow(UVerticalBox* Column, const FString& Name, ECataclysmLookGroup Group)
{
	namespace Mine = CataclysmLookPanelLook;

	USizeBox* Height = WidgetTree->ConstructWidget<USizeBox>();
	Height->SetHeightOverride(Mine::ButtonHeightPx);
	UHorizontalBox* Row = WidgetTree->ConstructWidget<UHorizontalBox>();
	Height->SetContent(Row);
	if (!Name.IsEmpty())
	{
		USizeBox* NameBox = WidgetTree->ConstructWidget<USizeBox>();
		NameBox->SetWidthOverride(Mine::SliderNamePx);
		NameBox->SetContent(AddWords(Name, Mine::WordPoints, CataclysmFrontEndLook::Grey()));
		Row->AddChildToHorizontalBox(NameBox)->SetVerticalAlignment(VAlign_Center);
	}
	bool bFirst = true;
	for (const FCataclysmLookChoice& Each : Offered(Group))
	{
		UHorizontalBoxSlot* CellSlot = Row->AddChildToHorizontalBox(AddCell(Group, Each));
		CellSlot->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		CellSlot->SetPadding(FMargin(bFirst ? 0.0f : Mine::CellGapPx, 0.0f, 0.0f, 0.0f));
		bFirst = false;
	}
	Column->AddChildToVerticalBox(Height)->SetHorizontalAlignment(HAlign_Fill);
}

void UCataclysmCharacterLookPanel::Build()
{
	namespace Mine = CataclysmLookPanelLook;

	// NEVER A SCROLL BAR: where the room is lower than the choices, all of them shrink together.
	UScaleBox* Fits = WidgetTree->ConstructWidget<UScaleBox>();
	Fits->SetStretch(EStretch::ScaleToFit);
	Fits->SetStretchDirection(EStretchDirection::DownOnly);
	WidgetTree->RootWidget = Fits;
	USizeBox* Sheet = WidgetTree->ConstructWidget<USizeBox>();
	Sheet->SetWidthOverride(Width);
	UScaleBoxSlot* SheetSlot = Cast<UScaleBoxSlot>(Fits->AddChild(Sheet));
	SheetSlot->SetHorizontalAlignment(HAlign_Center);
	SheetSlot->SetVerticalAlignment(VAlign_Top);
	UVerticalBox* Column = WidgetTree->ConstructWidget<UVerticalBox>();
	Sheet->SetContent(Column);

	const auto AddGap = [this, Column](float Px)
	{
		USizeBox* Gap = WidgetTree->ConstructWidget<USizeBox>();
		Gap->SetHeightOverride(Px);
		Column->AddChildToVerticalBox(Gap);
	};

	AddRow(Column, FString(), ECataclysmLookGroup::Sex);
	AddGap(Mine::PartGapPx);

	UTextBlock* Unused = nullptr;
	UTextBlock* HeightWord = nullptr;
	const bool bWoman = Look.IsWoman();
	HeightSlider = AddSlider(Column, TEXT("Height"), TEXT("short"), TEXT("tall"),
							 static_cast<float>(CataclysmCharacterLook::LeastHeightCm(bWoman)),
							 static_cast<float>(CataclysmCharacterLook::MostHeightCm(bWoman)), 1.0f, HeightWord);
	HeightValue = HeightWord;
	WeightSlider = AddSlider(Column, TEXT("Weight"), TEXT("thin"), TEXT("heavy"), CataclysmCharacterLook::LeastSlider,
							 CataclysmCharacterLook::MostSlider, 0.1f, Unused);
	MuscleSlider = AddSlider(Column, TEXT("Muscle"), TEXT("little"), TEXT("much"), CataclysmCharacterLook::LeastSlider,
							 CataclysmCharacterLook::MostSlider, 0.1f, Unused);
	HeightSlider->OnValueChanged.AddDynamic(this, &UCataclysmCharacterLookPanel::HandleHeightChanged);
	WeightSlider->OnValueChanged.AddDynamic(this, &UCataclysmCharacterLookPanel::HandleWeightChanged);
	MuscleSlider->OnValueChanged.AddDynamic(this, &UCataclysmCharacterLookPanel::HandleMuscleChanged);

	// THE FACES, every one of this sex in sight as a small picture; the number of the chosen one stands at the heading.
	ChosenWords.Add(static_cast<uint8>(ECataclysmLookGroup::Face), CataclysmFrontEndLook::AddHeading(*WidgetTree, *Column, TEXT("Face"), Mine::PartGapPx));
	AddFaces(Column);

	const auto AddPart = [this](UVerticalBox* To, const TCHAR* Name, ECataclysmLookGroup Group)
	{
		ChosenWords.Add(static_cast<uint8>(Group), CataclysmFrontEndLook::AddHeading(*WidgetTree, *To, Name, CataclysmLookPanelLook::PartGapPx));
		AddList(To, Group);
	};
	AddPart(Column, TEXT("Hair"), ECataclysmLookGroup::Hair);
	AddPart(Column, TEXT("Hair color"), ECataclysmLookGroup::HairColour);

	AddPart(Column, TEXT("Skin tone"), ECataclysmLookGroup::SkinTone);
	AddPart(Column, TEXT("Eye color"), ECataclysmLookGroup::EyeColour);

	// THE BEARDS STAND LAST, so that nothing else moves when a woman has none. Their cells are made for a man, whoever the panel
	// opens with.
	UVerticalBox* Beards = WidgetTree->ConstructWidget<UVerticalBox>();
	Column->AddChildToVerticalBox(Beards);
	BeardPart = Beards;
	{
		TGuardValue<FCataclysmCharacterLook> AsAMan(Look, Look.AsSex(false));
		AddPart(Beards, TEXT("Beard"), ECataclysmLookGroup::Beard);
	}
}

void UCataclysmCharacterLookPanel::BuildTreeIfNeeded()
{
	if (WidgetTree && !WidgetTree->RootWidget)
	{
		Build();
		ShowOnThePanel();
	}
}

TSharedRef<SWidget> UCataclysmCharacterLookPanel::RebuildWidget()
{
	BuildTreeIfNeeded();
	return Super::RebuildWidget();
}
