// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Blueprint/UserWidget.h"
#include "Character/CataclysmCharacterLook.h"
#include "Components/Button.h"
#include "CoreMinimal.h"
#include "CataclysmCharacterLookPanel.generated.h"

class ACataclysmFigureStage;
class UBorder;
class UImage;
class UPanelWidget;
class USlider;
class UTextBlock;
class UVerticalBox;

/** What of a look is chosen by pressing one of several things. The three sliders are not here. */
enum class ECataclysmLookGroup : uint8
{
	Sex,
	Face,
	Hair,
	Beard,
	HairColour,
	SkinTone,
	EyeColour
};

/** One thing to press: a word, a small picture or a swatch. It says which it is, which a plain button's click does not. */
UCLASS()
class CATACLYSM_API UCataclysmLookCell : public UButton
{
	GENERATED_BODY()

public:
	/** The group and the name a press chooses. */
	ECataclysmLookGroup Group = ECataclysmLookGroup::Sex;
	FName Choice;

	/** The word on it, where it shows one. */
	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Words;

	/** A FACE'S BUTTON ONLY: its picture, shown in place of the word where this machine has the face's picture, and the room it
	 *  stands in, which is hidden where the sex has no face for this button. */
	UPROPERTY(Transient)
	TObjectPtr<UImage> Picture;

	UPROPERTY(Transient)
	TObjectPtr<UWidget> Room;

	/** Whether it shows a colour, or a picture, and so no word. */
	bool bSwatch = false;
	bool bPicture = false;

	/** Whether it was last drawn as the chosen one. */
	bool bDrawnChosen = false;

	/** Whoever wants to hear of a press. */
	TFunction<void(ECataclysmLookGroup, FName)> WhenPressed;

	/** What a press does. Public so that a test, which has no mouse, can press it. */
	UFUNCTION()
	void Press();
};

/**
 * THE CHOICES OF A CHARACTER'S LOOK, everything in sight at once: man or woman, three sliders, every face of that sex (sixteen men,
 * thirteen women), every hairstyle, every beard (for a man), and the colours of hair, skin and eyes. The owner, 2026-12-30: "Let's just do the sliders, give them a bunch of
 * different hairstyles to pick from, skin tones, eye color, hair color"; and of another screen, 2026-12-27: "Right now you have to
 * click through the entire list to find the one you want and that's terrible." So nothing here is a list to click through.
 *
 * IT HOLDS THE LOOK and shows every change on the figure at once (`ACataclysmFigureStage::Show`), a slider while it is dragged. A
 * choice about the face, hair, beard or a colour brings the face near; one about the body shows the whole figure.
 *
 * BUILT IN C++, with no Widget Blueprint, as the pause screen is: the new-character screen puts it into its right side, and so does
 * the screen that changes the look of a character that exists. Every function works without a widget and without a stage, which is
 * what a test has.
 *
 * A HAIRSTYLE'S PICTURE is `/Game/PlayerBodies/Pictures/T_Hair_<Hair>`, a beard's `T_Beard_<Beard>`, a face's `T_Face_<Face>`. Those
 * files are not in git: where a list has none its buttons say the names in plain words instead, and a face's button its number.
 *
 * THE FACES' BUTTONS ARE AS MANY AS THE SEX WITH MORE FACES HAS, in two rows of pictures. A change of sex gives each button the
 * other sex's face of its number, and hides the buttons that sex has no face for. Only the small pictures are loaded for them: a
 * head, its skin and its brows are loaded when the face is chosen (`CataclysmPlayerFigure::Dress`).
 */
UCLASS()
class CATACLYSM_API UCataclysmCharacterLookPanel : public UUserWidget
{
	GENERATED_BODY()

public:
	/** The panel's inner width, in the units a screen 1080 high is laid out in. */
	static constexpr float Width = 584.0f;

	/** The stage the choices are shown on. Shows the look there at once, and leaves the camera where it is. */
	void UseStage(ACataclysmFigureStage* InStage);

	/** The look to begin from: a character's own, or a new one's. Brought into its limits. */
	void SetLook(const FCataclysmCharacterLook& InLook);

	/** The look as it is chosen now, always an allowed one. */
	const FCataclysmCharacterLook& GetLook() const { return Look; }

	/**
	 * Chooses `Name` of `Group`. False, and nothing changed, for a name its list does not have: a man's face for a woman, a beard for
	 * a woman. THE OTHER SEX KEEPS WHAT CAN BE KEPT (`FCataclysmCharacterLook::AsSex`); the hairstyle a new character of one sex
	 * begins with becomes the other's, and the beard a man had comes back with him. THERE AND BACK IS NO CHANGE: hair and height too.
	 */
	bool Choose(ECataclysmLookGroup Group, FName Name);

	void SetHeightCm(int32 HeightCm);
	void SetWeight(float Weight);
	void SetMuscle(float Muscle);

	/** What `Group` holds now, and the plain word for it. */
	FName Chosen(ECataclysmLookGroup Group) const;
	FString ChosenWord(ECataclysmLookGroup Group) const;

	/** Everything `Group` offers now: a woman's faces for a woman, no beards for her. */
	TConstArrayView<FCataclysmLookChoice> Offered(ECataclysmLookGroup Group) const;

	/** Where the picture of a hairstyle, a beard or a face lies. Empty for every other group. */
	static FString PictureOf(ECataclysmLookGroup Group, FName Name);

	/** The height in words, "180 cm". */
	static FString HeightWords(int32 HeightCm);

	/** Builds the widgets once. `RebuildWidget` calls it; a test calls it after `Initialize`. */
	void BuildTreeIfNeeded();

	/** For tests: everything that can be pressed now (a face's button the sex has no face for is not among them), and the sliders. */
	const TArray<TObjectPtr<UCataclysmLookCell>>& Cells() const { return AllCells; }
	UCataclysmLookCell* CellOf(ECataclysmLookGroup Group, FName Name) const;
	USlider* GetHeightSlider() const { return HeightSlider; }
	USlider* GetWeightSlider() const { return WeightSlider; }
	USlider* GetMuscleSlider() const { return MuscleSlider; }
	bool BeardsAreShown() const;

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;

private:
	UFUNCTION()
	void HandleHeightChanged(float Value);

	UFUNCTION()
	void HandleWeightChanged(float Value);

	UFUNCTION()
	void HandleMuscleChanged(float Value);

	/** Takes `Next`, allowed, shows it on the figure and on the panel, and turns the camera to the face or to the whole figure. */
	void Take(const FCataclysmCharacterLook& Next, bool bFace);

	/** The widgets say what `Look` says. Does nothing without them. */
	void ShowOnThePanel();

	void Build();
	UTextBlock* AddWords(const FString& Text, float Points, const FLinearColor& Colour);
	USlider* AddSlider(UVerticalBox* Column, const FString& Name, const FString& Low, const FString& High, float Least, float Most,
					   float Step, UTextBlock*& OutValue);
	UCataclysmLookCell* NewCell(ECataclysmLookGroup Group, FName Name);
	UCataclysmLookCell* AddCell(ECataclysmLookGroup Group, const FCataclysmLookChoice& Choice);
	void AddFaces(UVerticalBox* Column);
	void ShowTheFaceOn(UCataclysmLookCell& Cell, const FCataclysmLookChoice& Face);
	void AddList(UVerticalBox* Column, ECataclysmLookGroup Group);
	void AddRow(UVerticalBox* Column, const FString& Name, ECataclysmLookGroup Group);

	FCataclysmCharacterLook Look;

	/** Whether the panel is setting its own sliders, which is no move of the player's. */
	bool bShowing = false;

	/** The beard the man had when he was made a woman, for when he comes back. */
	FName BeardOfTheMan;

	/** The look before the last change of sex and right after it, for the way back. Of no meaning until there was one. */
	bool bChangedSex = false;
	FCataclysmCharacterLook BeforeTheSwitch;
	FCataclysmCharacterLook AfterTheSwitch;

	TWeakObjectPtr<ACataclysmFigureStage> Stage;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UCataclysmLookCell>> AllCells;

	/** The faces' buttons, in the order of their numbers: as many as the sex with more faces has. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UCataclysmLookCell>> FaceCells;

	UPROPERTY(Transient)
	TObjectPtr<USlider> HeightSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> WeightSlider;

	UPROPERTY(Transient)
	TObjectPtr<USlider> MuscleSlider;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> HeightValue;

	/** The words beside the headings of the lists that show no words of their own, by group. */
	UPROPERTY(Transient)
	TMap<uint8, TObjectPtr<UTextBlock>> ChosenWords;

	/** The beards with their heading, hidden for a woman. */
	UPROPERTY(Transient)
	TObjectPtr<UWidget> BeardPart;
};
