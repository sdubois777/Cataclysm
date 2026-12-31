// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "CataclysmCharacterLook.generated.h"

/**
 * WHAT A CHARACTER LOOKS LIKE: the record the new-character screen fills, the character's save keeps and
 * `CataclysmPlayerFigure::Dress` makes a figure of. The owner, 2026-12-30: "Let's just do the sliders, give them a bunch of different
 * hairstyles to pick from, skin tones, eye color, hair color. That should be good enough for now". `docs/DECISIONS.md` of that day.
 *
 * EVERY VALUE IS A PLAIN NAME OR A NUMBER, the sex too, so that a record holding a word nobody knows still loads: the save's reader
 * refuses a whole record for an enum value it cannot name. `Allowed` is what such a record becomes: a number outside its limits is
 * brought to the nearest, a name nobody knows becomes the default.
 *
 * HEIGHT IS FOR THE EYE ONLY (the decision's second judgement): reach, speed, hit zone, camera and the size of the weapon in the hand
 * are the same for everybody.
 *
 * THE NAMES ARE HELD BY SAVES and by the files of `/Game/PlayerBodies`: never rename one. The words a button shows may change freely.
 */
USTRUCT(BlueprintType)
struct CATACLYSM_API FCataclysmCharacterLook
{
	GENERATED_BODY()

	/** `Man` or `Woman`. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName Sex = TEXT("Man");

	/** Whole centimetres: a man 165 to 195, a woman 160 to 190. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	int32 HeightCm = 180;

	/** -1 (thin) to 1 (heavy). */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	float Weight = 0.0f;

	/** -1 (little) to 1 (much). */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	float Muscle = 0.0f;

	/** A face of this sex: `CataclysmCharacterLook::Faces`. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName Face = TEXT("ManM");

	/** A hairstyle of `CataclysmCharacterLook::Hairstyles`, `None` for a bald head. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName Hair = TEXT("S_Casual");

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName HairColour = TEXT("DarkBrown");

	/** A beard of `CataclysmCharacterLook::Beards`, `None` for none. A woman's is always `None`. */
	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName Beard = NAME_None;

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName SkinTone = TEXT("Tone3");

	UPROPERTY(SaveGame, EditAnywhere, BlueprintReadWrite, Category = "Cataclysm|Look")
	FName EyeColour = TEXT("Brown");

	bool IsWoman() const;

	/** The look a new character of that sex begins with. The record's own defaults are the man's. */
	static FCataclysmCharacterLook DefaultFor(bool bWoman);

	/** This look with every value inside its limits and every name one of its list. A look that is allowed comes back unchanged. */
	FCataclysmCharacterLook Allowed() const;

	/**
	 * This look as the other sex wears it, allowed: the face of the same number, the height as far from that sex's default as it was
	 * from this one's, no beard on a woman. Everything else is kept. The same sex gives `Allowed`.
	 */
	FCataclysmCharacterLook AsSex(bool bWoman) const;

	/** By how much the figure is larger or smaller than it was made: `HeightCm / FigureHeightCm`, of the allowed height. */
	float Scale() const;

	bool operator==(const FCataclysmCharacterLook& Other) const;
	bool operator!=(const FCataclysmCharacterLook& Other) const { return !(*this == Other); }
};

/** One thing to choose: the name a save holds, the plain words its button shows, and the colour of its swatch where it is a colour. */
struct FCataclysmLookChoice
{
	const TCHAR* Name = nullptr;
	const TCHAR* Shown = nullptr;
	FColor Swatch = FColor(0, 0, 0, 0);
};

/**
 * The limits and the lists of a character's look. `tools/tests/test_the_character_look_lists.py` holds the scripts that make the files
 * of `/Game/PlayerBodies` to the same names.
 */
namespace CataclysmCharacterLook
{
	/** The names of the two sexes. */
	CATACLYSM_API extern const FName Man;
	CATACLYSM_API extern const FName Woman;

	/** How tall the figure is as it was made, both sexes: the scale of a figure is its height by this. */
	inline constexpr float FigureHeightCm = 180.5f;

	inline constexpr int32 LeastHeightCmMan = 165;
	inline constexpr int32 MostHeightCmMan = 195;
	inline constexpr int32 DefaultHeightCmMan = 180;
	inline constexpr int32 LeastHeightCmWoman = 160;
	inline constexpr int32 MostHeightCmWoman = 190;
	inline constexpr int32 DefaultHeightCmWoman = 172;

	CATACLYSM_API int32 LeastHeightCm(bool bWoman);
	CATACLYSM_API int32 MostHeightCm(bool bWoman);
	CATACLYSM_API int32 DefaultHeightCm(bool bWoman);

	/** The ends of the weight slider and of the muscle slider. */
	inline constexpr float LeastSlider = -1.0f;
	inline constexpr float MostSlider = 1.0f;

	/** The four morph targets every mesh of a figure has. */
	CATACLYSM_API extern const FName WeightLowMorph;
	CATACLYSM_API extern const FName WeightHighMorph;
	CATACLYSM_API extern const FName MuscleLowMorph;
	CATACLYSM_API extern const FName MuscleHighMorph;

	/** What a slider at `Value` sets its two morph targets to: the high one to max(Value, 0), the low one to max(-Value, 0). */
	CATACLYSM_API void MorphWeights(float Value, float& OutLow, float& OutHigh);

	/** The faces of a sex, 16 men's and 13 women's, each shown as its number. */
	CATACLYSM_API TConstArrayView<FCataclysmLookChoice> Faces(bool bWoman);

	/** Every hairstyle, for both sexes; the first is `None`, shown as "Bald". */
	CATACLYSM_API TConstArrayView<FCataclysmLookChoice> Hairstyles();

	/** Every beard, for men; the first is `None`. */
	CATACLYSM_API TConstArrayView<FCataclysmLookChoice> Beards();

	CATACLYSM_API TConstArrayView<FCataclysmLookChoice> HairColours();
	CATACLYSM_API TConstArrayView<FCataclysmLookChoice> SkinTones();
	CATACLYSM_API TConstArrayView<FCataclysmLookChoice> EyeColours();

	/** The entry of that name, or null. */
	CATACLYSM_API const FCataclysmLookChoice* Find(TConstArrayView<FCataclysmLookChoice> List, FName Name);

	/** Which place in its list a name has, or `INDEX_NONE`. */
	CATACLYSM_API int32 IndexOf(TConstArrayView<FCataclysmLookChoice> List, FName Name);

	/** The hairstyle a new character of that sex begins with. */
	CATACLYSM_API FName DefaultHair(bool bWoman);

	/** The face a new character of that sex begins with, and one made before looks were chosen wears. */
	CATACLYSM_API FName DefaultFace(bool bWoman);
}
