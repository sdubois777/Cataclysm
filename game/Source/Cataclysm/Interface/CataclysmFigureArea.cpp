// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmFigureArea.h"

#include "Blueprint/WidgetLayoutLibrary.h"
#include "Character/CataclysmFigureStage.h"
#include "Engine/TextureRenderTarget2D.h"
#include "InputCoreTypes.h"
#include "Rendering/DrawElements.h"
#include "Widgets/Layout/SDPIScaler.h"

void UCataclysmFigureArea::UseStage(ACataclysmFigureStage* InStage)
{
	GivenStage = InStage;
	Picture = FSlateBrush();
	Picture.SetResourceObject(InStage ? InStage->GetPicture() : nullptr);
}

void UCataclysmFigureArea::TurnTheFigureBy(float Pixels)
{
	if (ACataclysmFigureStage* On = Stage())
	{
		On->TurnBy(Pixels * DegreesAPixel);
	}
}

void UCataclysmFigureArea::MoveTheViewBy(float WheelSteps)
{
	if (ACataclysmFigureStage* On = Stage())
	{
		On->MoveNearerBy(WheelSteps);
	}
}

float UCataclysmFigureArea::AcrossFor(const FVector2D& ScreenSize, float FreeSpaceMiddleX)
{
	return ScreenSize.Y > 0.0 ? static_cast<float>((FreeSpaceMiddleX - ScreenSize.X / 2.0) / ScreenSize.Y) : 0.0f;
}

float UCataclysmFigureArea::FitFor(const FVector2D& Units)
{
	// NO SIZE YET, on the first frame, is no reason to shrink.
	return Units.X > 0.0 && Units.Y > 0.0 ? static_cast<float>(FMath::Min3(1.0, Units.X / LeastWidth, Units.Y / LeastHeight)) : 1.0f;
}

TSharedRef<SWidget> UCataclysmFigureArea::FitToTheScreen(UUserWidget& Screen, const TSharedRef<SWidget>& Content)
{
	return SNew(SDPIScaler)
		.DPIScale_Lambda([WeakScreen = TWeakObjectPtr<UUserWidget>(&Screen)]()
		{
			UUserWidget* On = WeakScreen.Get();
			return On && On->GetWorld() ? FitFor(FVector2D(UWidgetLayoutLibrary::GetViewportWidgetGeometry(On).GetLocalSize())) : 1.0f;
		})
		[
			Content
		];
}

void UCataclysmFigureArea::NativeConstruct()
{
	Super::NativeConstruct();
	// IT TAKES THE MOUSE ITSELF: a user widget lets it through to what lies behind.
	SetVisibility(ESlateVisibility::Visible);
}

void UCataclysmFigureArea::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	// THE FIGURE STANDS IN THE MIDDLE OF THE FREE SPACE. Asked each frame, of what was last drawn: the first frame has no size yet.
	ACataclysmFigureStage* On = Stage();
	if (!On || On->GetPicture() || MyGeometry.GetLocalSize().X <= 0.0) // in a picture of its own it stands in the middle
	{
		return;
	}
	const FGeometry Screen = UWidgetLayoutLibrary::GetViewportWidgetGeometry(this);
	const FVector2D ScreenSize(Screen.GetLocalSize());
	if (ScreenSize.Y <= 0.0)
	{
		return;
	}
	const FVector2D Middle(Screen.AbsoluteToLocal(MyGeometry.LocalToAbsolute(MyGeometry.GetLocalSize() * 0.5)));
	const float Across = AcrossFor(ScreenSize, static_cast<float>(Middle.X));
	if (!FMath::IsNearlyEqual(Across, On->StandsAcross(), 1.0e-4f))
	{
		On->StandAcross(Across);
	}
}

int32 UCataclysmFigureArea::NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
										FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
										bool bParentEnabled) const
{
	if (Stage() && Picture.GetResourceObject())
	{
		// THE PICTURE'S OWN ALPHA SAYS NOTHING: a capture leaves in it what the engine used it for.
		FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), &Picture,
								   ESlateDrawEffect::IgnoreTextureAlpha, FLinearColor::White);
		++LayerId;
	}
	return Super::NativePaint(Args, AllottedGeometry, MyCullingRect, OutDrawElements, LayerId, InWidgetStyle, bParentEnabled);
}

FReply UCataclysmFigureArea::NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bTurning = true;
		// THE MOUSE IS HELD, so the figure goes on turning when the hand leaves the free space.
		return FReply::Handled().CaptureMouse(TakeWidget());
	}
	return Super::NativeOnMouseButtonDown(InGeometry, InMouseEvent);
}

FReply UCataclysmFigureArea::NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bTurning && InMouseEvent.GetEffectingButton() == EKeys::LeftMouseButton)
	{
		bTurning = false;
		return FReply::Handled().ReleaseMouseCapture();
	}
	return Super::NativeOnMouseButtonUp(InGeometry, InMouseEvent);
}

FReply UCataclysmFigureArea::NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	if (bTurning)
	{
		TurnTheFigureBy(static_cast<float>(InMouseEvent.GetCursorDelta().X));
		return FReply::Handled();
	}
	return Super::NativeOnMouseMove(InGeometry, InMouseEvent);
}

FReply UCataclysmFigureArea::NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent)
{
	MoveTheViewBy(InMouseEvent.GetWheelDelta());
	return FReply::Handled();
}

void UCataclysmFigureArea::NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent)
{
	Super::NativeOnMouseCaptureLost(CaptureLostEvent);
	bTurning = false;
}
