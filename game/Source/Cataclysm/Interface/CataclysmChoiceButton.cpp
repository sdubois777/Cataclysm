// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmChoiceButton.h"
#include "Blueprint/WidgetTree.h"
#include "Components/Button.h"
#include "Components/ButtonSlot.h"
#include "Components/HorizontalBox.h"
#include "Components/HorizontalBoxSlot.h"
#include "Components/Image.h"
#include "Components/TextBlock.h"
#include "Brushes/SlateColorBrush.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Interface/CataclysmCraftingLook.h"
#include "Interface/CataclysmFrontEndLook.h"
#include "Engine/AssetManager.h"
#include "Engine/StreamableManager.h"
#include "Engine/Texture2D.h"

void UCataclysmChoiceButton::SetChoice(FName InValue, const FText& InLabel,
									   bool bInChosen, bool bInAvailable)
{
	Value = InValue;
	Label = InLabel;
	bChosen = bInChosen;
	bAvailable = bInAvailable;
	RefreshDisplay();
}

void UCataclysmChoiceButton::SetLabelScale(float Scale)
{
	// A SCALE OF NOTHING OR LESS IS A MISTAKE ABOVE RATHER THAN A REQUEST FOR
	// INVISIBLE WORDS. `SmallestLabelPoints` catches the rest of the way down.
	LabelScale = FMath::Max(0.01f, Scale);
	RefreshDisplay();
}

int32 UCataclysmChoiceButton::LabelPoints() const
{
	return ChoiceLabel
		? FMath::RoundToInt(static_cast<float>(ChoiceLabel->GetFont().Size))
		: 0;
}

void UCataclysmChoiceButton::Press()
{
	// A DISABLED BUTTON IS STILL PRESSED BY A TEST, and by anything else that
	// calls this directly, so the rule lives here rather than only in the
	// button's enabled state. Without it, a damage type a weapon cannot carry
	// could be chosen by any route that is not a mouse.
	if (!bAvailable)
	{
		return;
	}

	OnChoiceClicked.Broadcast(Value);
}

void UCataclysmChoiceButton::NativeConstruct()
{
	Super::NativeConstruct();

	if (ChoiceButton)
	{
		// CLEARED FIRST. NativeConstruct runs again every time the widget is
		// added to the viewport, and a delegate added twice fires twice, which
		// would choose an option and then choose it again.
		ChoiceButton->OnClicked.RemoveAll(this);
		ChoiceButton->OnClicked.AddDynamic(this,
										   &UCataclysmChoiceButton::HandleClicked);
	}

	// WHATEVER `SetChoice` WAS TOLD BEFORE THE WIDGETS EXISTED. The screen makes
	// these and describes them in one breath, which happens before Slate has
	// built anything, so without this the first thing a player sees is
	// twenty-two blank buttons.
	RefreshDisplay();
}

void UCataclysmChoiceButton::SetMarkColour(const FLinearColor& Colour)
{
	MarkColour = Colour;
	bHasMarkColour = true;
	RefreshDisplay();
}

void UCataclysmChoiceButton::SetPlainFace()
{
	bPlainFace = true;
	RefreshDisplay();
}

void UCataclysmChoiceButton::SetFrontEndFace(const FVector2D& LeastSize, float LabelShare)
{
	bFrontEndFace = true;
	SetMinimumDesiredSize(LeastSize);
	SetLabelScale(LabelShare);
}

void UCataclysmChoiceButton::SetNote(const FString& InNote)
{
	NoteBehind = InNote;
	RefreshDisplay();
}

void UCataclysmChoiceButton::RefreshNote()
{
	namespace Look = CataclysmFrontEndLook;
	if (!ChoiceButton || !ChoiceLabel || !WidgetTree || (NoteBehind.IsEmpty() && !BehindLabel))
	{
		return;
	}
	if (!BehindLabel)
	{
		// THE BUTTON HOLDS ONE CHILD, its label, so the two go into a row and the row into the button.
		UHorizontalBox* const Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		BehindLabel = Look::AddWords(*WidgetTree, FString(), Look::WordPoints, Look::Grey());
		BehindLabel->SetTextOverflowPolicy(ETextOverflowPolicy::Ellipsis);
		Row->AddChildToHorizontalBox(ChoiceLabel)->SetVerticalAlignment(VAlign_Center);
		UHorizontalBoxSlot* const Behind = Row->AddChildToHorizontalBox(BehindLabel);
		Behind->SetPadding(FMargin(16.0f, 0.0f, 0.0f, 0.0f));
		Behind->SetVerticalAlignment(VAlign_Center);
		Behind->SetSize(FSlateChildSize(ESlateSizeRule::Fill));
		if (UButtonSlot* const Inside = Cast<UButtonSlot>(ChoiceButton->SetContent(Row)))
		{
			Inside->SetHorizontalAlignment(HAlign_Fill);
			Inside->SetVerticalAlignment(VAlign_Center);
		}
	}
	BehindLabel->SetText(FText::FromString(NoteBehind));
}

void UCataclysmChoiceButton::GivePlainFace(UButton* Button)
{
	namespace Look = CataclysmCraftingLook;
	if (!Button)
	{
		return;
	}
	const auto Framed = [](const FLinearColor& Face)
	{ return FSlateRoundedBoxBrush(FSlateColor(Face), 0.0f, FSlateColor(Look::Edge()), 1.0f); };
	FButtonStyle Style = Button->GetStyle();
	Style.SetNormal(Framed(Look::Lift()));
	Style.SetHovered(Framed(Look::PlainHover()));
	Style.SetPressed(Framed(Look::Panel()));
	Style.SetDisabled(Framed(Look::Lift()));
	Button->SetStyle(Style);
	Button->SetBackgroundColor(FLinearColor::White);
}

void UCataclysmChoiceButton::GiveEveryButtonThePlainFace(const UUserWidget& Screen)
{
	if (!Screen.WidgetTree)
	{
		return;
	}
	Screen.WidgetTree->ForEachWidget([](UWidget* Widget)
	{
		if (UCataclysmChoiceButton* const Choice = Cast<UCataclysmChoiceButton>(Widget))
		{
			Choice->SetPlainFace();
			return;
		}
		GivePlainFace(Cast<UButton>(Widget));
	});
}

void UCataclysmChoiceButton::SetDimmed(bool bInDimmed)
{
	bDimmed = bInDimmed;
	RefreshDisplay();
}

void UCataclysmChoiceButton::SetPicture(const FString& Path)
{
	PicturePath = Path;
	RefreshDisplay();
}

void UCataclysmChoiceButton::RefreshPicture()
{
	if (!ChoiceButton || !ChoiceLabel || !WidgetTree || PicturePath == PictureShown)
	{
		return;
	}
	PictureShown = PicturePath;
	if (!Picture)
	{
		// THE BUTTON HOLDS ONE CHILD, its label, so the two go into a row and the row into the button.
		UHorizontalBox* const Row = WidgetTree->ConstructWidget<UHorizontalBox>();
		Picture = WidgetTree->ConstructWidget<UImage>();
		Picture->SetDesiredSizeOverride(FVector2D(PictureSize, PictureSize));
		ChoiceLabel->RemoveFromParent();
		UHorizontalBoxSlot* const Left = Row->AddChildToHorizontalBox(Picture);
		Left->SetPadding(FMargin(0.0f, 0.0f, 8.0f, 0.0f));
		Left->SetVerticalAlignment(VAlign_Center);
		Row->AddChildToHorizontalBox(ChoiceLabel)->SetVerticalAlignment(VAlign_Center);
		// TO THE LEFT, so that the pictures of a column stand under one another whatever the length of their labels.
		if (UButtonSlot* const Inside = Cast<UButtonSlot>(ChoiceButton->SetContent(Row)))
		{
			Inside->SetHorizontalAlignment(HAlign_Left);
		}
	}
	if (PicturePath.IsEmpty())
	{
		Picture->SetVisibility(ESlateVisibility::Collapsed);
		return;
	}
	// HIDDEN UNTIL IT IS HERE, keeping its room: an image without a picture is a white square.
	Picture->SetVisibility(ESlateVisibility::Hidden);
	const FSoftObjectPath Wanted(PicturePath);
	UAssetManager::GetStreamableManager().RequestAsyncLoad(Wanted, FStreamableDelegate::CreateWeakLambda(this,
		[this, Wanted, For = PicturePath]()
		{
			UTexture2D* const Here = Cast<UTexture2D>(Wanted.ResolveObject());
			if (Here && Picture && PictureShown == For)
			{
				Picture->SetBrushFromTexture(Here);
				Picture->SetVisibility(ESlateVisibility::HitTestInvisible);
			}
		}));
}

void UCataclysmChoiceButton::RefreshDisplay()
{
	RefreshPicture();
	RefreshNote();

	if (ChoiceLabel)
	{
		ChoiceLabel->SetText(Label);
		ChoiceLabel->SetColorAndOpacity(FSlateColor(
			(!bAvailable || bDimmed) ? UnavailableColour
						: (bChosen ? ChosenColour : PlainColour)));

		FSlateFontInfo Font = ChoiceLabel->GetFont();

		// THE BLUEPRINT'S OWN SIZE, READ THE FIRST TIME THERE IS A LABEL TO READ
		// IT FROM. See `DesignedLabelPoints`: reading the current size instead
		// would shrink the words a little more on every redraw.
		if (DesignedLabelPoints <= 0)
		{
			DesignedLabelPoints =
				FMath::RoundToInt(static_cast<float>(Font.Size));
		}

		// ROUNDED DOWN AND NOT TO NEAREST. A screen scales the BOX by exactly
		// the scale it asks for, and a font size can only be a whole number of
		// points, so rounding to nearest can make the words a LARGER share of
		// their designed size than the box is of its designed size -- at a scale
		// of 0.8, 16 points rounds to 13, which is 0.81. Measured on 2026-08-31:
		// that alone put "Outpost 100%" 11 pixels outside a box it fitted at
		// full size. Rounding down can only ever leave room.
		const int32 Points = FMath::Max(
			SmallestLabelPoints,
			FMath::FloorToInt(DesignedLabelPoints * LabelScale));

		// ONLY WHEN IT MOVED. `SetFont` rebuilds the text block's layout, and
		// this runs on every redraw of a screen holding 25 of these.
		if (FMath::RoundToInt(static_cast<float>(Font.Size)) != Points)
		{
			Font.Size = Points;
			ChoiceLabel->SetFont(Font);
		}
	}

	if (ChoiceButton)
	{
		ChoiceButton->SetIsEnabled(bAvailable);

		if (bFrontEndFace)
		{
			namespace Look = CataclysmFrontEndLook;
			ChoiceButton->SetStyle(Look::Cell(Look::Lift(), Look::PlainHover(), bChosen, FMargin(NoteBehind.IsEmpty() ? 6.0f : 16.0f, 4.0f)));
			ChoiceButton->SetBackgroundColor(FLinearColor::White);
		}
		else if (bPlainFace)
		{
			GivePlainFace(ChoiceButton);
		}

		// A FLAT SQUARE OF THE MARK'S COLOUR, lighter under the cursor and darker pressed, so a hover still shows. Only
		// for a button told a colour: a button told neither this nor the plain face keeps the Widget Blueprint's style.
		if (bHasMarkColour)
		{
			FButtonStyle Style = ChoiceButton->GetStyle();
			const FLinearColor Lighter = FMath::Lerp(MarkColour, FLinearColor::White, 0.3f).CopyWithNewOpacity(MarkColour.A);
			Style.SetNormal(FSlateColorBrush(MarkColour));
			Style.SetHovered(FSlateColorBrush(Lighter));
			Style.SetPressed(FSlateColorBrush(MarkColour * FLinearColor(0.75f, 0.75f, 0.75f, 1.0f)));
			Style.SetDisabled(FSlateColorBrush(MarkColour));
			ChoiceButton->SetStyle(Style);
			ChoiceButton->SetBackgroundColor(FLinearColor::White);
		}
	}
}

void UCataclysmChoiceButton::NativeOnMouseEnter(const FGeometry& Geometry,
												const FPointerEvent& Event)
{
	Super::NativeOnMouseEnter(Geometry, Event);

	// EVEN WHEN THE BUTTON IS DISABLED. A node that cannot take a point is
	// the node a player most wants to read, because the question they have
	// is why it cannot.
	OnChoiceHovered.Broadcast(Value);
}

void UCataclysmChoiceButton::HandleClicked()
{
	Press();
}
