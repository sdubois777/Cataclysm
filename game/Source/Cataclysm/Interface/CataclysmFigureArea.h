// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "CoreMinimal.h"
#include "CataclysmFigureArea.generated.h"

class ACataclysmFigureStage;

/**
 * THE FREE MIDDLE OF A SCREEN WITH A FIGURE BEHIND IT: see-through, and it takes the mouse. Dragging in it turns the figure on its stage
 * (`ACataclysmFigureStage`), the wheel brings the camera from the whole figure to the face, and the figure stands in this area's
 * middle, wherever the screen's size and the interface's size have put it. The new-character screen has one, and so has the screen
 * that changes the look of a character that exists.
 */
UCLASS()
class CATACLYSM_API UCataclysmFigureArea : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The stage behind the screen. Without one, or when it has been taken away, nothing here does anything. */
	void UseStage(ACataclysmFigureStage* InStage);
	ACataclysmFigureStage* Stage() const { return GivenStage.Get(); }

	/** How far the figure turns for each pixel it is dragged: a drag across 900 pixels turns it once round. */
	static constexpr float DegreesAPixel = 0.4f;

	/** A drag of so many pixels to the right: the figure's front goes with the hand. */
	void TurnTheFigureBy(float Pixels);

	/** The wheel, so many steps forward: the camera goes nearer the face, and back to the whole figure. */
	void MoveTheViewBy(float WheelSteps);

	/**
	 * Where the middle of the free space lies, as `ACataclysmFigureStage::CameraFor` wants it: how far to the right of the screen's
	 * middle, as a share of the screen's height. The figure stands there.
	 */
	static float AcrossFor(const FVector2D& ScreenSize, float FreeSpaceMiddleX);

	/** The least room a screen with a figure is laid out for, in interface units: the two panels, and the figure between them. */
	static constexpr float LeastWidth = 1920.0f;
	static constexpr float LeastHeight = 1080.0f;

	/** By how much such a screen is shrunk in a room of `Units`, so that nothing is cut off and the figure keeps its place: 1 or less. */
	static float FitFor(const FVector2D& Units);

	/**
	 * `Content`, a whole screen, shrunk by `FitFor` where the room is smaller than it needs: at an interface size of 150% a screen 1080
	 * high has 720 units, and the panels at the sides would leave the figure 80. The screens return it from their `RebuildWidget`.
	 */
	static TSharedRef<SWidget> FitToTheScreen(UUserWidget& Screen, const TSharedRef<SWidget>& Content);

	virtual void NativeConstruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	/** A stage that is seen in a picture (`ACataclysmFigureStage::ForAPicture`) is drawn here, over the whole area. */
	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
							  FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
							  bool bParentEnabled) const override;
	virtual FReply NativeOnMouseButtonDown(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseButtonUp(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseMove(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual FReply NativeOnMouseWheel(const FGeometry& InGeometry, const FPointerEvent& InMouseEvent) override;
	virtual void NativeOnMouseCaptureLost(const FCaptureLostEvent& CaptureLostEvent) override;

private:
	/** Whether the pressed mouse is turning the figure. */
	bool bTurning = false;

	TWeakObjectPtr<ACataclysmFigureStage> GivenStage;

	/** The stage's picture, when it has one. */
	FSlateBrush Picture;
};
