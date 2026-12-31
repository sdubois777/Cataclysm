// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "CataclysmChoiceButton.generated.h"

class UButton;
class UImage;
class UTextBlock;

/** Which option was clicked, by the name the screen knows it as. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCataclysmChoiceClicked,
										   FName, Value);

/** Which option the cursor moved on to. */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FCataclysmChoiceHovered,
										   FName, Value);

/**
 * One option in a list the player picks from: a weapon type, a damage type.
 *
 * WHY THE SCREEN DOES NOT PLACE THESE BY HAND. There are fourteen weapon types
 * and eight damage types, and both lists come out of a data table. A layout
 * holding twenty-two buttons drawn one at a time would have to be edited every
 * time the design workbook gained a weapon, and a designer would have no way to
 * know which button was which. So the screen holds two empty panels and fills
 * them with copies of this, which is the ordinary UMG arrangement for a list
 * whose length is not known when the layout is drawn.
 *
 * THE THREE STATES IT HAS TO SHOW, and they are not the same question:
 *
 *   available and not chosen   an option the player could take
 *   available and chosen       the one they have taken
 *   not available              a real option that this choice rules out --
 *                              War damage on a Staff, for instance, which the
 *                              design excludes because War has no caster build
 *
 * A NOT-AVAILABLE OPTION IS SHOWN AND DISABLED RATHER THAN HIDDEN, so the
 * player learns which weapons carry which damage types, which is the one thing
 * this screen is teaching. A damage type the weapon does carry and no skill is
 * written for is not one of these three: the screen makes no button for it
 * (`UCataclysmCharacterCreationWidget::OfferedDamageTypes`).
 */
UCLASS()
class CATACLYSM_API UCataclysmChoiceButton : public UUserWidget
{
	GENERATED_BODY()

public:
	/** Clicked, carrying the value this button stands for. */
	UPROPERTY(BlueprintAssignable, Category = "Cataclysm|Creation")
	FCataclysmChoiceClicked OnChoiceClicked;

	/**
	 * The cursor moved on to it, carrying the same value.
	 *
	 * WHY A SCREEN WANTS THIS AND NOT ONLY THE CLICK. The passive tree draws 74
	 * nodes and a node is far too small at a fitted zoom to hold its own
	 * description. Reading what a node does has to be possible without spending
	 * a point on it, and hovering is how every game in the genre answers that.
	 *
	 * A DISABLED BUTTON STILL REPORTS IT, unlike the click. A node that cannot
	 * take a point is exactly the node a player most wants to read, because the
	 * question they have is why not.
	 */
	UPROPERTY(BlueprintAssignable, Category = "Cataclysm|Creation")
	FCataclysmChoiceHovered OnChoiceHovered;

	/**
	 * What this button stands for and how it should look.
	 *
	 * SAFE TO CALL BEFORE THE WIDGET IS CONSTRUCTED, and it has to be: the
	 * screen creates these and sets them up in the same breath. Everything it
	 * writes is kept, and `NativeConstruct` writes it into the widgets when they
	 * arrive.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Creation")
	void SetChoice(FName InValue, const FText& InLabel, bool bInChosen,
				   bool bInAvailable);

	/**
	 * How big the words are, as a share of the size the Widget Blueprint gave
	 * them.
	 *
	 * WHY A SCREEN WOULD ASK. A screen that works out its own size for these --
	 * the empire overview fits 25 cities into whatever panel it is given, and
	 * the passive tree fits up to 74 nodes -- shrinks the BOX and cannot shrink
	 * the words, because the font size lives in the Blueprint. The result is a
	 * box a fifth smaller holding text the same size as before, which is cut off
	 * rather than smaller. Issue #1089.
	 *
	 * ONE MEANS THE BLUEPRINT'S OWN SIZE, which is what every caller that never
	 * asks gets. The character creator lays these out in a list with room to
	 * spare and wants nothing to do with this.
	 *
	 * IT REMEMBERS THE DESIGNED SIZE RATHER THAN COMPOUNDING. Asking for half
	 * and then for half again gives half of the designed size and not a quarter,
	 * so a screen may call this on every redraw.
	 *
	 * SAFE TO CALL BEFORE THE WIDGET IS CONSTRUCTED, like `SetChoice`. What it
	 * is told is kept and written in when the widgets arrive.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Creation")
	void SetLabelScale(float Scale);

	/**
	 * The smallest the words are ever drawn, in points.
	 *
	 * BELOW THIS THEY ARE NOT WORDS. A screen scaled far enough down would ask
	 * for a font of one point, which draws a smudge. What a player does at that
	 * size is read the line under the map instead, which every screen using
	 * these has.
	 */
	static constexpr int32 SmallestLabelPoints = 7;

	/** What the words are being drawn at now, in points. 0 before the widget
	 *  exists. For tests, and for a screen that wants to know. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	int32 LabelPoints() const;

	/** The label `SetChoice` last gave. For a test reading what a screen wrote on a button: the skill screen's (issue
	 *  #837 slice 2) and the passive tree's mark tests (2026-11-24). Both branches added this accessor; the trees base
	 *  keeps development's and drops the second declaration, which stopped the build. */
	const FText& GetLabel() const { return Label; }

	/** The value this button stands for. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	FName GetChoiceValue() const { return Value; }

	/** Whether this is the option currently taken. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	bool IsChosen() const { return bChosen; }

	/**
	 * Draw the label as unavailable while the button stays enabled.
	 *
	 * FOR SOMETHING THAT CAN BE READ BUT NOT TAKEN. Issue #2064: the passive
	 * tree screen dims the two classes of a damage type that were not chosen,
	 * and a player still has to be able to open them to read what they offer.
	 * `SetChoice`'s availability disables the button, so it cannot say that.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Creation")
	void SetDimmed(bool bInDimmed);

	/**
	 * Draw the button's body as a flat square of this colour, for a tree's mark.
	 *
	 * THE EMPIRE TREE SCREEN'S MARKS, 2026-11-27: the button style's own grey drew every node alike, and the preview the
	 * owner approved draws an ordinary node, a keystone and a capstone in three colours. The label keeps its state
	 * colours (`SetDimmed`, chosen). A button never told this keeps the Widget Blueprint's style. SAFE TO CALL BEFORE
	 * THE WIDGET IS CONSTRUCTED, like `SetChoice`.
	 */
	void SetMarkColour(const FLinearColor& Colour);

	/**
	 * Give the button the forge's plain look: a dark face with a light edge, lighter under the cursor. The Widget Blueprint's
	 * own light gray face leaves white words hard to read (seen in the packaged game, 2026-12-30). SAFE TO CALL BEFORE THE
	 * WIDGET IS CONSTRUCTED, like `SetChoice`.
	 */
	void SetPlainFace();

	/**
	 * Give the button the front end's look instead (`CataclysmFrontEndLook`): framed in gold while it is chosen, its words small, and
	 * at least `LeastSize` large, so that the choices of a list stand in even columns. The list of characters and the new-character
	 * screen ask for it; it goes before the plain look, which every screen gives all its buttons. SAFE TO CALL BEFORE THE WIDGET IS
	 * CONSTRUCTED, like `SetChoice`.
	 */
	void SetFrontEndFace(const FVector2D& LeastSize, float LabelShare);

	/**
	 * Quieter words behind the label, and both to the left: a character's level, weapon and run behind its name. They are cut with
	 * three dots where the button ends. NOT TOGETHER WITH `SetPicture`, which arranges the button in its own way.
	 */
	void SetNote(const FString& InNote);

	/** What `SetNote` last gave. For tests. */
	const FString& GetNote() const { return NoteBehind; }

	/** The same look for a screen's own button, "Respec" or "Close". Does nothing without one. */
	static void GivePlainFace(UButton* Button);

	/** The same look for every button a screen holds now, its lists' choice buttons and its own. Call it when the lists are
	 *  filled. A chosen option keeps its gold words, one that cannot be taken its gray ones. */
	static void GiveEveryButtonThePlainFace(const UUserWidget& Screen);

	/** The colour `SetMarkColour` last gave, and whether it was ever given. For tests. */
	const FLinearColor& GetMarkColour() const { return MarkColour; }
	bool HasMarkColour() const { return bHasMarkColour; }

	/**
	 * Show this picture to the left of the label: the skills page's, for a skill that has one (`FCataclysmSkillPictures`).
	 * An empty path shows none, which is what every other screen's button does. SAFE TO CALL BEFORE THE WIDGET IS
	 * CONSTRUCTED, like `SetChoice`. The picture loads in the background, so the page opens without it and never waits.
	 */
	void SetPicture(const FString& Path);

	/** What `SetPicture` last gave. For tests. */
	const FString& GetPicture() const { return PicturePath; }

	/** How large that picture is, in the units the Widget Blueprint is laid out in. */
	static constexpr float PictureSize = 44.0f;

	/** Whether the label is drawn dimmed by `SetDimmed`. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	bool IsDimmed() const { return bDimmed; }

	/** Whether this option can be taken at all. */
	UFUNCTION(BlueprintPure, Category = "Cataclysm|Creation")
	bool IsAvailable() const { return bAvailable; }

	/**
	 * What the click handler does, separated from the click.
	 *
	 * PUBLIC SO A TEST CAN PRESS IT. The automation command passes `-nullrhi`,
	 * so no test can produce a real mouse click on a real button; calling this
	 * is the nearest thing to pressing it, and it is the whole of what pressing
	 * it does.
	 */
	UFUNCTION(BlueprintCallable, Category = "Cataclysm|Creation")
	void Press();

	//~ UUserWidget
	virtual void NativeConstruct() override;
	virtual void NativeOnMouseEnter(const FGeometry& Geometry,
									const FPointerEvent& Event) override;
	//~ End UUserWidget

protected:
	/**
	 * The button itself.
	 *
	 * `BindWidget` RATHER THAN `BindWidgetOptional`, so a Widget Blueprint
	 * without one refuses to compile. A choice button with no button in it is
	 * not a partial layout, it is a button that cannot be clicked.
	 */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UButton> ChoiceButton;

	/** The words on it. Required for the same reason. */
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UTextBlock> ChoiceLabel;

	/**
	 * The colour of an option that has been taken, and of one that has not.
	 *
	 * HERE RATHER THAN IN THE BLUEPRINT BECAUSE THE STATE IS DECIDED HERE. Which
	 * of the two a particular button gets is a judgement about the game, and
	 * `docs/DECISIONS.md` puts those in C++. What the two colours actually ARE
	 * is a look, which is why they are `EditAnywhere`: a designer opening
	 * `WBP_ChoiceButton` sets them and this file never has to change.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Creation")
	FLinearColor ChosenColour = FLinearColor(1.0f, 0.85f, 0.45f, 1.0f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Creation")
	FLinearColor PlainColour = FLinearColor(0.96f, 0.94f, 0.92f, 1.0f);

	/**
	 * The colour of an option this choice rules out.
	 *
	 * DIMMED AND STILL READABLE, which is the point of the value chosen. A
	 * player has to be able to read which damage types a Staff cannot carry --
	 * that is the information the disabled state carries and the only reason
	 * the button is still drawn rather than removed.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Creation")
	FLinearColor UnavailableColour = FLinearColor(0.44f, 0.47f, 0.51f, 1.0f);

	/** Writes the current state into the two bound widgets, if they exist. Virtual so the crafting screen's tab
	 *  (`UCataclysmCraftTab`) can also show its underline. */
	virtual void RefreshDisplay();

private:
	/** Bound to the button's click. Forwards to `Press`. */
	UFUNCTION()
	void HandleClicked();

	FName Value;
	FText Label;
	bool bChosen = false;
	bool bAvailable = true;
	bool bDimmed = false;

	/** What `SetMarkColour` was last told, and whether it was told at all. */
	FLinearColor MarkColour = FLinearColor::White;
	bool bHasMarkColour = false;

	/** Whether `SetPlainFace` was called, and `SetFrontEndFace`. */
	bool bPlainFace = false;
	bool bFrontEndFace = false;

	/** Makes and fills the words behind the label. */
	void RefreshNote();

	/** What `SetNote` was last told. */
	FString NoteBehind;

	/** Made the first time there is a note, so that no other screen's button has one. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> BehindLabel;

	/** Makes, fills or hides the picture beside the label. */
	void RefreshPicture();

	/** What `SetPicture` was last told, and what the image shows now. */
	FString PicturePath;
	FString PictureShown;

	/** Made the first time there is a picture, so that no other screen's button has one. */
	UPROPERTY(Transient)
	TObjectPtr<UImage> Picture;

	/** What `SetLabelScale` was last told. */
	float LabelScale = 1.0f;

	/**
	 * The font size the Widget Blueprint gave the label, read once.
	 *
	 * READ RATHER THAN WRITTEN DOWN, because what size the words are is a look
	 * and `docs/DECISIONS.md` puts looks in the Blueprint. Zero means it has not
	 * been read yet, which is true until Slate has built the label.
	 *
	 * WITHOUT REMEMBERING IT, SCALING WOULD COMPOUND. `RefreshDisplay` runs
	 * again every time the widget is added to the viewport and every time a
	 * screen redraws, so reading the CURRENT size and multiplying would shrink
	 * the words a little more each time until they vanished.
	 */
	int32 DesignedLabelPoints = 0;
};
