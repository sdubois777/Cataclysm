// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmCharacterLook.h"

namespace CataclysmCharacterLook
{
	const FName Man(TEXT("Man"));
	const FName Woman(TEXT("Woman"));

	const FName WeightLowMorph(TEXT("Weight_Low"));
	const FName WeightHighMorph(TEXT("Weight_High"));
	const FName MuscleLowMorph(TEXT("Muscle_Low"));
	const FName MuscleHighMorph(TEXT("Muscle_High"));

	namespace
	{
		// THE LISTS. A name is what a save and a file of `/Game/PlayerBodies` hold; the words beside it are what a button shows; the
		// colour is the button's swatch, to be set by the bodies' author once each is seen in the game's light.

		// SIXTEEN MEN AND THIRTEEN WOMEN: every ready-made person of Epic's tool (the owner, 2026-12-31: "oh, if they have more faces
		// we can just use those"). A NAME IS WHAT A SAVE HOLDS, so the three of each sex that stood first keep theirs; the word is the
		// number a button shows where it has no picture. NO NAME OF EPIC'S IS SHOWN ANYWHERE: `tools/metahuman_bodies.py` holds which
		// of its people each name is.
		const FCataclysmLookChoice MensFaces[] = {
			{TEXT("ManA"), TEXT("1")},
			{TEXT("ManB"), TEXT("2")},
			{TEXT("ManC"), TEXT("3")},
			{TEXT("ManD"), TEXT("4")},
			{TEXT("ManE"), TEXT("5")},
			{TEXT("ManF"), TEXT("6")},
			{TEXT("ManG"), TEXT("7")},
			{TEXT("ManH"), TEXT("8")},
			{TEXT("ManI"), TEXT("9")},
			{TEXT("ManJ"), TEXT("10")},
			{TEXT("ManK"), TEXT("11")},
			{TEXT("ManL"), TEXT("12")},
			{TEXT("ManM"), TEXT("13")},
			{TEXT("ManN"), TEXT("14")},
			{TEXT("ManO"), TEXT("15")},
			{TEXT("ManP"), TEXT("16")},
		};

		const FCataclysmLookChoice WomensFaces[] = {
			{TEXT("WomanA"), TEXT("1")},
			{TEXT("WomanB"), TEXT("2")},
			{TEXT("WomanC"), TEXT("3")},
			{TEXT("WomanD"), TEXT("4")},
			{TEXT("WomanE"), TEXT("5")},
			{TEXT("WomanF"), TEXT("6")},
			{TEXT("WomanG"), TEXT("7")},
			{TEXT("WomanH"), TEXT("8")},
			{TEXT("WomanI"), TEXT("9")},
			{TEXT("WomanJ"), TEXT("10")},
			{TEXT("WomanK"), TEXT("11")},
			{TEXT("WomanL"), TEXT("12")},
			{TEXT("WomanM"), TEXT("13")},
		};

		// EPIC'S, by its own names without `Hair_`: the letter in front is the length (L long, M medium, S short). THE 34 THAT ARE
		// CARDS, in the order the owner's sheet of 2026-12-31 had them. Epic has four more that are paint in the scalp alone (the buzz
		// cut, the coiled buzz cut, the waves and the balding stubble): on a head in the game they read as a shadow and not as hair,
		// and they left the list.
		const FCataclysmLookChoice AllHairstyles[] = {
			{TEXT("None"), TEXT("Bald")},
			{TEXT("S_CurlyFade"), TEXT("Curly fade")},
			{TEXT("S_BrushCut"), TEXT("Brush cut")},
			{TEXT("S_AfroFade"), TEXT("Afro fade")},
			{TEXT("S_Casual"), TEXT("Casual")},
			{TEXT("S_Clean"), TEXT("Clean cut")},
			{TEXT("S_Messy"), TEXT("Messy")},
			{TEXT("S_SweptUp"), TEXT("Swept up")},
			{TEXT("S_SlickBack"), TEXT("Slicked back")},
			{TEXT("S_SideSweptFringe"), TEXT("Side-swept fringe, short")},
			{TEXT("S_Pixie"), TEXT("Pixie")},
			{TEXT("S_PulledBack"), TEXT("Pulled back")},
			{TEXT("S_Coil"), TEXT("Coils")},
			{TEXT("S_Cornrows"), TEXT("Cornrows")},
			{TEXT("S_BobLayered"), TEXT("Short layered bob")},
			{TEXT("S_LowPonytail"), TEXT("Low ponytail")},
			{TEXT("S_Updo"), TEXT("Updo")},
			{TEXT("S_UpdoBraids"), TEXT("Braided updo")},
			{TEXT("S_UpdoBuns"), TEXT("Buns")},
			{TEXT("S_HairLoss"), TEXT("Thinning")},
			{TEXT("S_RecedeMessy"), TEXT("Receding, messy")},
			{TEXT("M_FauxMohawk"), TEXT("Faux mohawk")},
			{TEXT("M_Mohawk"), TEXT("Mohawk")},
			{TEXT("M_Layered"), TEXT("Layered")},
			{TEXT("M_SideSweptFringe"), TEXT("Side-swept fringe, medium")},
			{TEXT("M_BobStraight"), TEXT("Straight bob")},
			{TEXT("M_BobBangs"), TEXT("Bob with bangs")},
			{TEXT("M_BobSlick"), TEXT("Slick bob")},
			{TEXT("M_BobMessy"), TEXT("Messy bob")},
			{TEXT("M_BobCurly"), TEXT("Curly bob")},
			{TEXT("M_TwistedBraids"), TEXT("Twisted braids")},
			{TEXT("L_Straight"), TEXT("Long straight")},
			{TEXT("L_StraightBangs"), TEXT("Long straight with bangs")},
			{TEXT("L_MessyClumps"), TEXT("Long messy")},
			{TEXT("L_AfroCurly"), TEXT("Long curly afro")},
		};

		const FCataclysmLookChoice AllBeards[] = {
			{TEXT("None"), TEXT("No beard")},
			{TEXT("Stubble"), TEXT("Stubble")},
			{TEXT("ShortFull"), TEXT("Short full beard")},
			{TEXT("LongFull"), TEXT("Long full beard")},
			{TEXT("Goatee"), TEXT("Goatee")},
			{TEXT("MustacheAndGoatee"), TEXT("Mustache and goatee")},
			{TEXT("MuttonChops"), TEXT("Mutton chops")},
			{TEXT("LongMustache"), TEXT("Long mustache")},
		};

		const FCataclysmLookChoice AllHairColours[] = {
			{TEXT("Black"), TEXT("Black"), FColor(15, 13, 12)},
			{TEXT("SoftBlack"), TEXT("Soft black"), FColor(36, 30, 27)},
			{TEXT("DarkBrown"), TEXT("Dark brown"), FColor(58, 40, 28)},
			{TEXT("Brown"), TEXT("Brown"), FColor(92, 62, 40)},
			{TEXT("LightBrown"), TEXT("Light brown"), FColor(130, 94, 62)},
			{TEXT("DarkBlond"), TEXT("Dark blond"), FColor(160, 126, 82)},
			{TEXT("Blond"), TEXT("Blond"), FColor(204, 170, 112)},
			{TEXT("Platinum"), TEXT("Platinum"), FColor(228, 214, 186)},
			{TEXT("Auburn"), TEXT("Auburn"), FColor(112, 48, 30)},
			{TEXT("Red"), TEXT("Red"), FColor(158, 66, 32)},
			{TEXT("GreyMixed"), TEXT("Grey mixed"), FColor(128, 124, 120)},
			{TEXT("White"), TEXT("White"), FColor(232, 230, 226)},
		};

		// FROM VERY PALE TO VERY DARK, warm ones and cool ones among them.
		// THE BUTTONS' COLOURS ARE WHAT THE GAME SHOWS: each tone's cheek in the sandbox's sun. Tone1, Tone2, Tone4, Tone5 and Tone8
		// as the film of the lists measured them (take 5, 2026-12-31, `lists_measured.json`); Tone3, Tone6 and Tone7 moved after it
		// and are what those measurements give for their new places in Epic's field (`metahuman_bodies.py`, `TONES`), not measured.
		const FCataclysmLookChoice AllSkinTones[] = {
			{TEXT("Tone1"), TEXT("Very pale"), FColor(210, 163, 141)},
			{TEXT("Tone2"), TEXT("Light"), FColor(203, 148, 119)},
			{TEXT("Tone3"), TEXT("Light olive"), FColor(186, 133, 110)},
			{TEXT("Tone4"), TEXT("Tan"), FColor(184, 120, 84)},
			{TEXT("Tone5"), TEXT("Olive"), FColor(164, 104, 74)},
			{TEXT("Tone6"), TEXT("Brown"), FColor(152, 91, 60)},
			{TEXT("Tone7"), TEXT("Dark"), FColor(130, 77, 55)},
			{TEXT("Tone8"), TEXT("Very dark"), FColor(109, 64, 46)},
		};

		const FCataclysmLookChoice AllEyeColours[] = {
			{TEXT("DarkBrown"), TEXT("Dark brown"), FColor(48, 30, 20)},
			{TEXT("Brown"), TEXT("Brown"), FColor(92, 58, 32)},
			{TEXT("Hazel"), TEXT("Hazel"), FColor(124, 100, 52)},
			{TEXT("Amber"), TEXT("Amber"), FColor(168, 116, 40)},
			{TEXT("Green"), TEXT("Green"), FColor(84, 122, 74)},
			{TEXT("Grey"), TEXT("Grey"), FColor(128, 138, 144)},
			{TEXT("Blue"), TEXT("Blue"), FColor(70, 112, 168)},
			{TEXT("PaleBlue"), TEXT("Pale blue"), FColor(148, 186, 216)},
		};

		/** The name if the list has it, otherwise `Default`. */
		FName NameOrDefault(TConstArrayView<FCataclysmLookChoice> List, FName Name, FName Default)
		{
			return Find(List, Name) ? Name : Default;
		}
	}

	int32 LeastHeightCm(bool bWoman)
	{
		return bWoman ? LeastHeightCmWoman : LeastHeightCmMan;
	}

	int32 MostHeightCm(bool bWoman)
	{
		return bWoman ? MostHeightCmWoman : MostHeightCmMan;
	}

	int32 DefaultHeightCm(bool bWoman)
	{
		return bWoman ? DefaultHeightCmWoman : DefaultHeightCmMan;
	}

	void MorphWeights(float Value, float& OutLow, float& OutHigh)
	{
		const float Held = FMath::IsFinite(Value) ? FMath::Clamp(Value, LeastSlider, MostSlider) : 0.0f;
		OutHigh = FMath::Max(Held, 0.0f);
		OutLow = FMath::Max(-Held, 0.0f);
	}

	TConstArrayView<FCataclysmLookChoice> Faces(bool bWoman)
	{
		return bWoman ? MakeArrayView(WomensFaces) : MakeArrayView(MensFaces);
	}

	TConstArrayView<FCataclysmLookChoice> Hairstyles()
	{
		return MakeArrayView(AllHairstyles);
	}

	TConstArrayView<FCataclysmLookChoice> Beards()
	{
		return MakeArrayView(AllBeards);
	}

	TConstArrayView<FCataclysmLookChoice> HairColours()
	{
		return MakeArrayView(AllHairColours);
	}

	TConstArrayView<FCataclysmLookChoice> SkinTones()
	{
		return MakeArrayView(AllSkinTones);
	}

	TConstArrayView<FCataclysmLookChoice> EyeColours()
	{
		return MakeArrayView(AllEyeColours);
	}

	int32 IndexOf(TConstArrayView<FCataclysmLookChoice> List, FName Name)
	{
		for (int32 Index = 0; Index < List.Num(); ++Index)
		{
			if (Name == FName(List[Index].Name))
			{
				return Index;
			}
		}
		return INDEX_NONE;
	}

	const FCataclysmLookChoice* Find(TConstArrayView<FCataclysmLookChoice> List, FName Name)
	{
		const int32 Index = IndexOf(List, Name);
		return Index == INDEX_NONE ? nullptr : &List[Index];
	}

	FName DefaultHair(bool bWoman)
	{
		// A JUDGEMENT of the screen's author, to change freely: a plain short cut for a man, a plain medium one for a woman.
		return bWoman ? FName(TEXT("M_Layered")) : FName(TEXT("S_Casual"));
	}

	FName DefaultFace(bool bWoman)
	{
		// A JUDGEMENT of the coordinator on the pictures of all 29 (2026-12-31), to change freely: a lean man and a woman in their
		// thirties. BOTH HAVE THE NUMBER 13, so that changing the sex on the screen (`AsSex` keeps the number) goes from one to the other.
		return bWoman ? FName(TEXT("WomanM")) : FName(TEXT("ManM"));
	}
}

bool FCataclysmCharacterLook::IsWoman() const
{
	return Sex == CataclysmCharacterLook::Woman;
}

FCataclysmCharacterLook FCataclysmCharacterLook::DefaultFor(bool bWoman)
{
	FCataclysmCharacterLook Look;
	Look.Sex = bWoman ? CataclysmCharacterLook::Woman : CataclysmCharacterLook::Man;
	Look.HeightCm = CataclysmCharacterLook::DefaultHeightCm(bWoman);
	Look.Face = CataclysmCharacterLook::DefaultFace(bWoman);
	Look.Hair = CataclysmCharacterLook::DefaultHair(bWoman);
	return Look;
}

FCataclysmCharacterLook FCataclysmCharacterLook::Allowed() const
{
	using namespace CataclysmCharacterLook;

	// A SEX NOBODY KNOWS IS THE DEFAULT, a man. `FName` compares without case, so "woman" is a woman.
	const bool bWoman = IsWoman();
	const FCataclysmCharacterLook Default = DefaultFor(bWoman);

	FCataclysmCharacterLook Look;
	Look.Sex = Default.Sex;
	Look.HeightCm = FMath::Clamp(HeightCm, LeastHeightCm(bWoman), MostHeightCm(bWoman));
	// NOT A NUMBER IS THE MIDDLE: a clamp passes it through.
	Look.Weight = FMath::IsFinite(Weight) ? FMath::Clamp(Weight, LeastSlider, MostSlider) : 0.0f;
	Look.Muscle = FMath::IsFinite(Muscle) ? FMath::Clamp(Muscle, LeastSlider, MostSlider) : 0.0f;
	Look.Face = NameOrDefault(Faces(bWoman), Face, Default.Face);
	// `None` IS AN ENTRY OF BOTH LISTS, the bald head and the bare chin: `FName(TEXT("None"))` is `NAME_None`.
	Look.Hair = NameOrDefault(Hairstyles(), Hair, Default.Hair);
	Look.HairColour = NameOrDefault(HairColours(), HairColour, Default.HairColour);
	Look.Beard = bWoman ? FName(NAME_None) : NameOrDefault(Beards(), Beard, Default.Beard);
	Look.SkinTone = NameOrDefault(SkinTones(), SkinTone, Default.SkinTone);
	Look.EyeColour = NameOrDefault(EyeColours(), EyeColour, Default.EyeColour);
	return Look;
}

FCataclysmCharacterLook FCataclysmCharacterLook::AsSex(bool bWoman) const
{
	using namespace CataclysmCharacterLook;

	const FCataclysmCharacterLook Mine = Allowed();
	const bool bWasWoman = Mine.IsWoman();
	if (bWasWoman == bWoman)
	{
		return Mine;
	}
	FCataclysmCharacterLook Look = Mine;
	Look.Sex = bWoman ? Woman : Man;
	// THE FACE OF THE SAME NUMBER, the last one where this sex has fewer (sixteen men, thirteen women), and as much taller or shorter
	// than the usual of that sex as it was of this one.
	const int32 FaceNumber = FMath::Clamp(IndexOf(Faces(bWasWoman), Mine.Face), 0, Faces(bWoman).Num() - 1);
	Look.Face = FName(Faces(bWoman)[FaceNumber].Name);
	Look.HeightCm = Mine.HeightCm - DefaultHeightCm(bWasWoman) + DefaultHeightCm(bWoman);
	return Look.Allowed();
}

float FCataclysmCharacterLook::Scale() const
{
	const bool bWoman = IsWoman();
	const int32 Held = FMath::Clamp(HeightCm, CataclysmCharacterLook::LeastHeightCm(bWoman), CataclysmCharacterLook::MostHeightCm(bWoman));
	return static_cast<float>(Held) / CataclysmCharacterLook::FigureHeightCm;
}

bool FCataclysmCharacterLook::operator==(const FCataclysmCharacterLook& Other) const
{
	return Sex == Other.Sex && HeightCm == Other.HeightCm && Weight == Other.Weight && Muscle == Other.Muscle && Face == Other.Face
		&& Hair == Other.Hair && HairColour == Other.HairColour && Beard == Other.Beard && SkinTone == Other.SkinTone
		&& EyeColour == Other.EyeColour;
}
