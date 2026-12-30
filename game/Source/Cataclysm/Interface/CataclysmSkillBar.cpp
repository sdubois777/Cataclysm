// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmSkillBar.h"
#include "Interface/CataclysmHudScale.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmAilments.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmSkillSlots.h"
#include "AbilitySystem/CataclysmSkillTemplate.h"
// The summon skill, whose reserve the pop-up's cost line names. Issue #2802.
#include "AbilitySystem/CataclysmSkillTemplates.h"
// The health attribute, which the pop-up's cost line names a pool paid from health by. Issue #2801.
#include "AbilitySystem/CataclysmVitalAttributeSet.h"
// For a slot converted into a skill gadget. Ruled 2026-10-16.
#include "AbilitySystem/CataclysmMinion.h"
#include "AbilitySystem/CataclysmRisingCurse.h"
// For whether the player swings at all, which the basic attack gadget's line asks. Ruled 2026-10-16, stack 2.
#include "AbilitySystem/CataclysmBasicAttack.h"
#include "Items/CataclysmWeaponSlotsComponent.h"
#include "GameFramework/Pawn.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCombatOverlay.h"
#include "Interface/CataclysmSkillPictures.h"
#include "Interface/CataclysmTagWords.h"
#include "Player/CataclysmPlayerController.h"
// For each box's skill level. Issue #2764.
#include "Character/CataclysmSkillLevels.h"
#include "Character/CataclysmVoidModifiers.h"
#include "Player/CataclysmPlayerState.h"

const TCHAR* UCataclysmSkillBar::ReadyHex = TEXT("2A2E38FF");
const TCHAR* UCataclysmSkillBar::CoolingHex = TEXT("0A0C10C8");
const TCHAR* UCataclysmSkillBar::UnaffordableHex = TEXT("3A1F22FF");

// A LOCKED BOX IS DARKER AND COLDER THAN AN UNPAYABLE ONE, and it has to differ
// from every other state here or the bar would have two states drawn the same.
// `ALockedBoxLooksDifferentFromEveryOtherState` is what holds that.
const TCHAR* UCataclysmSkillBar::LockedHex = TEXT("1B2430FF");
const TCHAR* UCataclysmSkillBar::UnaffordablePictureHex = TEXT("6B7A9EFF");
const TCHAR* UCataclysmSkillBar::LockIronHex = TEXT("C9CED6FF");

// THE WORDS ARE NOT WHITE, so they are not read as another skill name. A pale
// blue against the dark boxes below them.
const TCHAR* UCataclysmSkillBar::LockedNoticeInkHex = TEXT("9FC4E8FF");
const TCHAR* UCataclysmSkillBar::EmptyHex = TEXT("16181EFF");
const TCHAR* UCataclysmSkillBar::BoxEdgeHex = TEXT("0A0B0EFF");

namespace
{
	/**
	 * Whether the skill bar is drawn.
	 *
	 * NAMED FOR THIS FILE, like every other console variable in this module.
	 * Unreal merges a module's `.cpp` files into one translation unit, so two
	 * files declaring the same file-scope name collide, and only once both are
	 * committed.
	 */
	static TAutoConsoleVariable<int32> CVarCataclysmShowSkillBar(
		TEXT("Cataclysm.ShowSkillBar"),
		1,
		TEXT("Draw the player's skill bar along the bottom of the screen. "
			 "0 hides it."),
		ECVF_Default);

	/** The ability granted into a slot, or null. Named for this file. */
	const UCataclysmGameplayAbility* CataclysmSkillBarAbilityIn(
		const UAbilitySystemComponent* Abilities, ECataclysmAbilitySlot Slot)
	{
		const FGameplayTag SlotTag = CataclysmAbilitySlots::Tag(Slot);
		if (!Abilities || !SlotTag.IsValid())
		{
			return nullptr;
		}

		// THE SLOT IS ON THE SPEC AND NOT ON THE ABILITY CLASS, because the
		// equipped weapon decides which skill sits in each slot:
		// `UCataclysmAbilitySystemComponent::GiveAbilityInSlot` stamps the
		// Slot.* tag onto the granted spec. Reading the class's own declared
		// slot instead would find nothing, because one placeholder class stands
		// in for six different slots.
		for (const FGameplayAbilitySpec& Spec : Abilities->GetActivatableAbilities())
		{
			if (!Spec.GetDynamicSpecSourceTags().HasTagExact(SlotTag))
			{
				continue;
			}

			// THE GRANTED INSTANCE, NOT THE CLASS DEFAULT OBJECT, AND THIS LINE
			// USED TO BE THE OTHER WAY. Issue #1810. `Spec.Ability` is the class
			// default object, and everything that tells one granted skill from
			// another is stamped on the INSTANCE:
			// `UCataclysmWeaponSlotsComponent` writes `SkillName`,
			// `SkillDescription`, `Params`, `SkillTags` and `CritChancePercent`
			// onto `Spec->GetPrimaryInstance()`, with its own comment saying why
			// -- one class stands for every skill of that shape.
			//
			// WHAT IT COST BEFORE THE LOCK WORK FOUND IT: every box showed its
			// slot's generic name. `DisplayedName()` returns `SkillName`, which
			// is empty on the class default object, so `Read` fell through to
			// `NameForEmptySlot` every time and the bar read "Heavy", "Special",
			// "Support", "Aura", "Ultimate", "Movement" whatever the weapon had
			// granted. The fallback written to stop an empty box was covering
			// it, and nothing noticed because nothing called `Read` with a real
			// character until the tests for issue #1810 did.
			//
			// A CLASS DEFAULT OBJECT IS STILL BETTER THAN NOTHING when there is
			// no instance: an ability granted but never instanced still fills
			// its slot, and a box that vanished would be worse than one naming
			// its slot.
			if (const UCataclysmGameplayAbility* Instance =
					Cast<UCataclysmGameplayAbility>(Spec.GetPrimaryInstance()))
			{
				return Instance;
			}
			return Cast<UCataclysmGameplayAbility>(Spec.Ability);
		}

		return nullptr;
	}

	/** The player controller driving a pawn, or null. Named for this file. */
	const ACataclysmPlayerController* CataclysmSkillBarControllerOf(const AActor* Player)
	{
		const APawn* Pawn = Cast<APawn>(Player);
		return Pawn ? Cast<ACataclysmPlayerController>(Pawn->GetController()) : nullptr;
	}
}

TArray<ECataclysmAbilitySlot> UCataclysmSkillBar::SlotsShown()
{
	// EVERY SLOT A PLAYER PRESSES, IN THE DESIGN DOCUMENT'S ORDER. The Basic
	// Attack is deliberately absent -- see the header for why.
	return {
		ECataclysmAbilitySlot::Heavy,
		ECataclysmAbilitySlot::Special,
		ECataclysmAbilitySlot::Support,
		ECataclysmAbilitySlot::Aura,
		ECataclysmAbilitySlot::Ultimate,
		ECataclysmAbilitySlot::Movement,
	};
}

int32 UCataclysmSkillBar::BoxUnder(const FVector2D& Point, int32 Count, float ViewportWidth, float ViewportHeight,
								   float Scale)
{
	const float Size = BoxSizePx * Scale;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const FVector2D At = BoxOriginFor(Index, Count, ViewportWidth, ViewportHeight, Scale);
		const bool bAcross = Point.X >= At.X && Point.X < At.X + Size; // A pop-up's: a box's right edge is outside it.
		const bool bDown = Point.Y >= At.Y && Point.Y < At.Y + Size;
		if (bAcross && bDown)
		{
			return Index;
		}
	}
	return INDEX_NONE;
}

const TCHAR* UCataclysmSkillBar::OpenScreenHint = TEXT("K: skills");

ECataclysmAbilitySlot UCataclysmSkillBar::KeyUnder(const TArray<FCataclysmSkillBarSlot>& Slots, const FVector2D& Point,
												   float ViewportWidth, float ViewportHeight, float Scale)
{
	const int32 Box = BoxUnder(Point, Slots.Num(), ViewportWidth, ViewportHeight, Scale);
	return Slots.IsValidIndex(Box) ? Slots[Box].Slot : ECataclysmAbilitySlot::None;
}

TArray<FString> UCataclysmSkillBar::PopupLinesFor(const FCataclysmSkillBarSlot& Slot)
{
	TArray<FString> Lines;
	if (Slot.Name.IsEmpty())
	{
		return Lines;
	}
	Lines.Add(Slot.Name);
	// AND ITS LEVEL UNDER THE NAME, for a skill that levels. Issue #2764.
	if (!Slot.SkillLevelText.IsEmpty())
	{
		Lines.Add(Slot.SkillLevelText);
	}
	// AND WHAT A PRESS COSTS, ABOVE THE DESCRIPTION. Issue #2801.
	const FString Cost = CostLineFor(Slot);
	if (!Cost.IsEmpty())
	{
		Lines.Add(Cost);
	}
	// AND WHAT AILMENTS IT LAYS, AND HOW STRONGLY, the owner's question from play on 2026-12-28.
	if (!Slot.AilmentText.IsEmpty())
	{
		Lines.Add(Slot.AilmentText);
	}

	// THE DESCRIPTION, AND THE TAGS LAST, each starting a line of its own.
	for (const FString& Text : {Slot.Description, Slot.TagsLine})
	{
		TArray<FString> Words;
		Text.ParseIntoArrayWS(Words);
		FString Line;
		for (const FString& Word : Words)
		{
			if (!Line.IsEmpty() && Line.Len() + 1 + Word.Len() > PopupWrapChars)
			{
				Lines.Add(Line);
				Line.Reset();
			}
			Line = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		}
		if (!Line.IsEmpty())
		{
			Lines.Add(Line);
		}
	}
	return Lines;
}

float UCataclysmSkillBar::BarWidthFor(int32 Count, float Scale)
{
	if (Count <= 0)
	{
		return 0.0f;
	}

	return (Count * BoxSizePx + (Count - 1) * BoxGapPx) * Scale;
}

float UCataclysmSkillBar::ScaleFor(float ViewportWidth, float ViewportHeight)
{
	return UCataclysmHudScale::For(ViewportWidth, ViewportHeight);
}

FVector2D UCataclysmSkillBar::BoxOriginFor(int32 Index, int32 Count,
										   float ViewportWidth, float ViewportHeight, float Scale)
{
	const float Width = BarWidthFor(Count, Scale);
	const float Left = (ViewportWidth - Width) * 0.5f;
	const float Top = ViewportHeight - (BottomMarginPx + BoxSizePx) * Scale;

	return FVector2D(Left + Index * (BoxSizePx + BoxGapPx) * Scale, Top);
}

float UCataclysmSkillBar::CooldownFractionFor(float Remaining, float Duration)
{
	if (Duration <= 0.0f || Remaining <= 0.0f)
	{
		return 0.0f;
	}

	return FMath::Clamp(Remaining / Duration, 0.0f, 1.0f);
}

FString UCataclysmSkillBar::CooldownTextFor(float Remaining)
{
	if (Remaining <= 0.0f)
	{
		return FString();
	}

	// TENTHS BELOW TEN SECONDS, WHOLE SECONDS ABOVE. See the header for why.
	// TENTHS BELOW A HUNDRED SECONDS, issue #3011: rounded up to whole seconds from ten, a 14.2 s wait read "15", and
	// the owner could not see a 15-to-14.2 s enchantment working. "99.9" is still four characters.
	if (Remaining < 100.0f)
	{
		return FString::Printf(TEXT("%.1f"), Remaining);
	}

	// ROUNDED UP, because rounding down would show "12" for a wait of 12.9
	// seconds and then show "12" again a second later. Counting down never shows
	// the same number twice this way, and it never claims to be over early.
	return FString::Printf(TEXT("%d"), FMath::CeilToInt(Remaining));
}

FString UCataclysmSkillBar::ChargesTextFor(int32 Held, int32 Maximum)
{
	if (Maximum <= 1)
	{
		return FString();
	}
	return FString::Printf(TEXT("x%d"), FMath::Max(0, Held));
}

FString UCataclysmSkillBar::BankedTextFor(int32 Held, int32 Most)
{
	if (Most <= 0)
	{
		return FString();
	}
	return FString::Printf(TEXT("%d/%d"), FMath::Clamp(Held, 0, Most), Most);
}

bool UCataclysmSkillBar::CanAfford(const UAbilitySystemComponent* AbilitySystem,
								   const FGameplayAttribute& Pool, float ManaCost)
{
	if (ManaCost <= 0.0f)
	{
		return true;
	}
	if (!AbilitySystem || !AbilitySystem->HasAttributeSetForAttribute(Pool))
	{
		return true;
	}
	if (UCataclysmGameplayAbility::PoolCovers(AbilitySystem, Pool, ManaCost))
	{
		return true;
	}

	// AND WHAT THE CAST ITSELF WOULD ACCEPT, when the pool asked about is the one
	// the cast pays from: a shield that protects mana pays beside it (D1-5), and
	// health pays at its price when mana is short. Issue #1515.
	return Pool == UCataclysmGameplayAbility::CostPool(AbilitySystem)
		&& UCataclysmGameplayAbility::PoolPaying(AbilitySystem, ManaCost).IsValid();
}

FString UCataclysmSkillBar::KeyTextFor(const FKey& Key)
{
	if (!Key.IsValid())
	{
		return FString();
	}

	// THE ENGINE'S SHORT NAME, AND A HAND-WRITTEN TABLE WAS TRIED FIRST AND
	// DELETED. `FKey` carries two names: `GetDisplayName(true)` gives "Right
	// Mouse Button", "Space Bar" and "One", none of which fits a 56 pixel box,
	// and `GetDisplayName(false)` gives "RMB", "Space" and "1".
	//
	// THE TABLE WAS FOUND TO BE DEAD BY BREAKING IT. It listed the mouse
	// buttons, the space bar and the number row with the spellings this
	// interface wanted; removing it and running the tests changed nothing at
	// all, because the short names already were those spellings. It was fifteen
	// lines that could drift from the engine without anything noticing.
	//
	// WHAT HOLDS THE ENGINE TO IT is `Cataclysm.SkillBar.EveryKeyTheGameBindsFitsInABox`,
	// which names the four spellings this interface depends on rather than
	// trusting them.
	return Key.GetDisplayName(/*bLongDisplayName=*/false).ToString();
}

FString UCataclysmSkillBar::NameForEmptySlot(ECataclysmAbilitySlot Slot)
{
	switch (Slot)
	{
	case ECataclysmAbilitySlot::BasicAttack:	return TEXT("Basic");
	case ECataclysmAbilitySlot::Heavy:			return TEXT("Heavy");
	case ECataclysmAbilitySlot::Special:		return TEXT("Special");
	case ECataclysmAbilitySlot::Support:		return TEXT("Support");
	case ECataclysmAbilitySlot::Aura:			return TEXT("Aura");
	case ECataclysmAbilitySlot::Ultimate:		return TEXT("Ultimate");
	case ECataclysmAbilitySlot::Movement:		return TEXT("Movement");
	default:									return FString();
	}
}

const TCHAR* UCataclysmSkillBar::KeyReference = TEXT("Space");
const TCHAR* UCataclysmSkillBar::LevelReference = TEXT("20");
const TCHAR* UCataclysmSkillBar::WaitReference = TEXT("99.9");
const TCHAR* UCataclysmSkillBar::UsesReference = TEXT("9/9");
const TCHAR* UCataclysmSkillBar::NameReference = TEXT("Pyroclasm");

float UCataclysmSkillBar::NameWidthPx(float Scale)
{
	return (BoxSizePx + BoxGapPx - NameSideClearPx * 2.0f) * Scale;
}

float UCataclysmSkillBar::NameScaleFor(FCataclysmMeasureText Measure, float Scale)
{
	const float Most = NameScaleMost * Scale;
	const float Width = static_cast<float>(Measure(NameReference, Most).X);
	return Width <= NameWidthPx(Scale) || Width <= 0.0f ? Most : Most * NameWidthPx(Scale) / Width;
}

FString UCataclysmSkillBar::ShortenToFit(const FString& Text, float Width, float Scale, FCataclysmMeasureText Measure)
{
	if (Measure(Text, Scale).X <= Width)
	{
		return Text;
	}

	// THE MARK COUNTS TOWARD THE WIDTH, so a shortened name is never wider than one that fitted. A full stop rather
	// than an ellipsis character, because the heads-up display's font is the engine's default and nothing has checked
	// that it carries one. A space left before the mark is dropped.
	for (int32 Kept = Text.Len() - 1; Kept > 1; --Kept)
	{
		const FString Cut = Text.Left(Kept).TrimEnd() + TEXT(".");
		if (Measure(Cut, Scale).X <= Width)
		{
			return Cut;
		}
	}
	return Text.Left(1) + TEXT(".");
}

TArray<FString> UCataclysmSkillBar::NameLinesFor(const FString& Name, float Width, float Scale,
												  FCataclysmMeasureText Measure)
{
	TArray<FString> Words;
	Name.ParseIntoArrayWS(Words);

	TArray<FString> Lines;
	int32 Next = 0;
	while (Next < Words.Num() && Lines.Num() < NameLinesMost)
	{
		FString Line = Words[Next++];
		while (Next < Words.Num() && Measure(Line + TEXT(" ") + Words[Next], Scale).X <= Width)
		{
			Line += TEXT(" ") + Words[Next++];
		}

		// THE LAST LINE TAKES WHAT IS LEFT, so the cut below marks that the name goes on.
		if (Lines.Num() == NameLinesMost - 1)
		{
			while (Next < Words.Num())
			{
				Line += TEXT(" ") + Words[Next++];
			}
		}
		Lines.Add(ShortenToFit(Line, Width, Scale, Measure));
	}
	return Lines;
}

FCataclysmPlacedText UCataclysmSkillBar::PlaceIn(const FString& Text, const FString& Reference, float ScaleMost,
												 const FBox2D& Place, ECataclysmTextAlign Across,
												 FCataclysmMeasureText Measure)
{
	FCataclysmPlacedText Placed;
	if (Text.IsEmpty())
	{
		return Placed;
	}

	const FVector2D Room = Place.GetSize();
	float Scale = ScaleMost;
	for (const FString& Sized : {Reference, Text})
	{
		const FVector2D At = Measure(Sized, ScaleMost);
		if (At.X > 0.0 && At.Y > 0.0)
		{
			Scale = FMath::Min(Scale, ScaleMost * static_cast<float>(FMath::Min(Room.X / At.X, Room.Y / At.Y)));
		}
	}

	// A FONT NEED NOT SCALE IN EXACT PROPORTION, since a line's height is rounded to whole pixels, so the size found
	// above is checked by measuring at it, and stepped down until it fits.
	FVector2D Size = Measure(Text, Scale);
	for (int32 Step = 0; Step < 8 && (Size.X > Room.X || Size.Y > Room.Y); ++Step)
	{
		Scale *= 0.95f;
		Size = Measure(Text, Scale);
	}

	const double Left = Across == ECataclysmTextAlign::Left ? Place.Min.X
		: Across == ECataclysmTextAlign::Right				 ? Place.Max.X - Size.X
															 : Place.GetCenter().X - Size.X * 0.5;
	Placed.Text = Text;
	Placed.Scale = Scale;
	Placed.Size = Size;
	Placed.TopLeft = FVector2D(Left, Place.GetCenter().Y - Size.Y * 0.5);
	return Placed;
}

bool UCataclysmSkillBar::NameIsWritten(const FCataclysmSkillBarSlot& Box)
{
	return Box.PicturePath.IsEmpty() || Box.bIsASkillGadget || Box.bIsASkillTrap;
}

bool UCataclysmSkillBar::LockIsDrawn(const FCataclysmSkillBarSlot& Box)
{
	return Box.bFilled && Box.bLocked && !Box.PicturePath.IsEmpty();
}

FCataclysmSkillBoxLock UCataclysmSkillBar::LockFor(const FVector2D& Origin, float Scale)
{
	// IN PIXELS OF A BOX OF 56, from its left edge and its foot: 12 wide and 12 tall, clear of the level bar.
	const auto Part = [&Origin, Scale](double Left, double Top, double Wide, double Tall)
	{
		const FVector2D At = Origin + FVector2D(Left, BoxSizePx - Top) * Scale;
		return FBox2D(At, At + FVector2D(Wide, Tall) * Scale);
	};
	FCataclysmSkillBoxLock Lock;
	Lock.Iron = {Part(6, 18, 8, 2), Part(6, 16, 2, 3), Part(12, 16, 2, 3), Part(4, 13, 12, 7)};
	Lock.Hole = Part(9, 11, 2, 3);
	return Lock;
}

FCataclysmSkillBoxText UCataclysmSkillBar::BoxTextFor(const FCataclysmSkillBarSlot& Box, const FVector2D& Origin,
													  FCataclysmMeasureText Measure, float Scale)
{
	const double Size = BoxSizePx * Scale;
	const double Inset = TextInsetPx * Scale;
	const double Left = Origin.X + Inset;
	const double Right = Origin.X + Size - Inset;
	const double Middle = Origin.X + Size * 0.5;
	const double Top = Origin.Y + Inset;
	const double Bottom = Origin.Y + Size - LevelBarPx * Scale - Inset;
	const double Line = (Bottom - Top) * EdgeLineShare;

	FCataclysmSkillBoxText Text;
	Text.Key = PlaceIn(Box.Key, KeyReference, EdgeScaleMost * Scale, FBox2D(FVector2D(Left, Top), FVector2D(Right, Top + Line)),
					   ECataclysmTextAlign::Centre, Measure);
	Text.Wait = PlaceIn(CooldownTextFor(Box.CooldownRemaining), WaitReference, WaitScaleMost * Scale,
						FBox2D(FVector2D(Left, Top + Line), FVector2D(Right, Bottom - Line)), ECataclysmTextAlign::Centre,
						Measure);
	if (Box.SkillLevel > 0 && !LockIsDrawn(Box))
	{
		Text.Level = PlaceIn(FString::FromInt(Box.SkillLevel), LevelReference, EdgeScaleMost * Scale,
							 FBox2D(FVector2D(Left, Bottom - Line), FVector2D(Middle, Bottom)), ECataclysmTextAlign::Left,
							 Measure);
	}

	// THE CHARGES AND THE WISPS HELD SHARE THE BOTTOM RIGHT CORNER, joined, for the box that holds both.
	const FString Charges = ChargesTextFor(Box.Charges, Box.MaxCharges);
	const FString Banked = BankedTextFor(Box.Banked, Box.BankedMost);
	const FString Uses = Charges.IsEmpty() || Banked.IsEmpty() ? Charges + Banked : Charges + TEXT(" ") + Banked;
	Text.Uses = PlaceIn(Uses, UsesReference, EdgeScaleMost * Scale,
						FBox2D(FVector2D(Middle, Bottom - Line), FVector2D(Right, Bottom)), ECataclysmTextAlign::Right,
						Measure);

	if (!NameIsWritten(Box))
	{
		return Text;
	}
	const float NameScale = NameScaleFor(Measure, Scale);
	double LineTop = Origin.Y + Size + NameGapPx * Scale;
	for (const FString& Words : NameLinesFor(Box.Name, NameWidthPx(Scale), NameScale, Measure))
	{
		FCataclysmPlacedText Placed;
		Placed.Text = Words;
		Placed.Scale = NameScale;
		Placed.Size = Measure(Words, NameScale);
		Placed.TopLeft = FVector2D(Middle - Placed.Size.X * 0.5, LineTop);
		LineTop += Placed.Size.Y;
		Text.Name.Add(Placed);
	}
	return Text;
}

FString UCataclysmSkillBar::BoxNoticesLine(const TArray<FCataclysmSkillBarSlot>& Slots)
{
	TArray<FString> Parts;
	for (const FCataclysmSkillBarSlot& Box : Slots)
	{
		for (const FString& Notice : {FervourTextFor(Box), SkillGadgetTextFor(Box), SkillTrapTextFor(Box)})
		{
			if (!Notice.IsEmpty())
			{
				Parts.Add(Box.Key.IsEmpty() ? Notice : FString::Printf(TEXT("%s: %s"), *Box.Key, *Notice));
			}
		}
	}
	return FString::Join(Parts, TEXT("   "));
}

TArray<FCataclysmPlacedText> UCataclysmSkillBar::StackAboveUnlessTheMapIsDrawn(
	bool bTheFloorMapIsDrawn, const TArray<TPair<FString, float>>& LinesFromTheBarUp, float CentreX, float BarTop,
	FCataclysmMeasureText Measure, float Scale)
{
	if (bTheFloorMapIsDrawn)
	{
		return {};
	}
	return StackAbove(LinesFromTheBarUp, CentreX, BarTop, Measure, Scale);
}

TArray<FCataclysmPlacedText> UCataclysmSkillBar::StackAbove(const TArray<TPair<FString, float>>& LinesFromTheBarUp,
															float CentreX, float BarTop, FCataclysmMeasureText Measure,
															float Scale)
{
	TArray<FCataclysmPlacedText> Placed;
	const double Gap = StackGapPx * Scale;
	double Floor = BarTop - Gap;
	for (const TPair<FString, float>& Line : LinesFromTheBarUp)
	{
		FCataclysmPlacedText Here;
		if (!Line.Key.IsEmpty())
		{
			Here.Text = Line.Key;
			Here.Scale = Line.Value * Scale;
			Here.Size = Measure(Line.Key, Here.Scale);
			Here.TopLeft = FVector2D(CentreX - Here.Size.X * 0.5, Floor - Here.Size.Y);
			Floor = Here.TopLeft.Y - Gap;
		}
		Placed.Add(Here);
	}
	return Placed;
}

FCataclysmPlacedText UCataclysmSkillBar::ScreenHintFor(int32 Count, float ViewportWidth, float ViewportHeight,
													   FCataclysmMeasureText Measure, float Scale)
{
	FCataclysmPlacedText Hint;
	if (Count <= 0)
	{
		return Hint;
	}
	const FVector2D Last = BoxOriginFor(Count - 1, Count, ViewportWidth, ViewportHeight, Scale);
	Hint.Text = OpenScreenHint;
	Hint.Scale = ScreenHintScale * Scale;
	Hint.Size = Measure(Hint.Text, Hint.Scale);
	Hint.TopLeft = FVector2D(Last.X + (BoxSizePx + ScreenHintGapPx) * Scale,
							 Last.Y + (BoxSizePx * Scale - Hint.Size.Y) * 0.5);
	return Hint;
}

FCataclysmPotionBoxText UCataclysmSkillBar::PotionTextFor(const FString& KeyText, const FString& DrinksText,
														  const FVector2D& Origin, float Size,
														  FCataclysmMeasureText Measure, float Scale)
{
	const double Inset = TextInsetPx * Scale;
	const double Left = Origin.X + Inset;
	const double Right = Origin.X + Size - Inset;
	const double Top = Origin.Y + Inset;
	const double Bottom = Origin.Y + Size - Inset;
	const double KeyBottom = Top + (Bottom - Top) * PotionKeyShare;

	FCataclysmPotionBoxText Text;
	Text.Key = PlaceIn(KeyText, TEXT("5"), EdgeScaleMost * Scale,
					   FBox2D(FVector2D(Left, Top), FVector2D(Origin.X + Size * 0.5, KeyBottom)), ECataclysmTextAlign::Left,
					   Measure);
	Text.Drinks = PlaceIn(DrinksText, TEXT("9"), PotionDrinksScaleMost * Scale,
						  FBox2D(FVector2D(Left, KeyBottom), FVector2D(Right, Bottom)), ECataclysmTextAlign::Centre, Measure);
	return Text;
}

float UCataclysmSkillBar::PotionScaleFor(int32 Count, float ViewportWidth, float ViewportHeight,
										 FCataclysmMeasureText Measure, float Scale)
{
	if (Count <= 0)
	{
		return Scale;
	}
	// The dark edge drawn round every box, skill and potion alike: `ACataclysmHUD::BarBackingInsetPx`.
	const float EdgePx = 2.0f;
	const FVector2D Last = BoxOriginFor(Count - 1, Count, ViewportWidth, ViewportHeight, Scale);
	double BarRight = Last.X + (BoxSizePx + EdgePx) * Scale;
	const FCataclysmPlacedText Hint = ScreenHintFor(Count, ViewportWidth, ViewportHeight, Measure, Scale);
	if (Hint.IsShown())
	{
		BarRight = FMath::Max(BarRight, Hint.Box().Max.X);
	}
	// From the screen's right edge to the first potion's dark edge, in pixels at a scale of 1: see
	// `UCataclysmPotions::BoxOriginFor`.
	const float RowPx = UCataclysmPotions::MarginPx + UCataclysmPotions::SlotCount * UCataclysmPotions::BoxSizePx
		+ (UCataclysmPotions::SlotCount - 1) * UCataclysmPotions::BoxGapPx + EdgePx;
	const double Room = ViewportWidth - BarRight - PotionsClearOfTheBarPx * Scale;
	return FMath::Clamp(static_cast<float>(Room / RowPx), 0.0f, Scale);
}

bool UCataclysmSkillBar::IsLocked(float LockValue)
{
	return LockValue > 0.0f;
}

bool UCataclysmSkillBar::EverySkillIsLocked(const TArray<FCataclysmSkillBarSlot>& Slots)
{
	int32 Holding = 0;
	for (const FCataclysmSkillBarSlot& Slot : Slots)
	{
		if (!Slot.bFilled)
		{
			continue;
		}
		++Holding;
		if (!Slot.bLocked)
		{
			return false;
		}
	}

	// A CHARACTER WITH NO SKILLS AT ALL IS NOT SILENCED, they are unarmed. Saying
	// every skill is locked to somebody who has none would be true and useless,
	// and it would put the words on screen for the frames after a pawn appears
	// and before its weapon grants anything -- which is the fault issue #653 was
	// reported as, arriving from a new direction.
	return Holding > 0;
}

FString UCataclysmSkillBar::OwnStacksEntry(const TArray<FName>& Stats, int32 Held,
										  int32 Cap, bool bConsecutiveHits)
{
	const FName Attack(TEXT("attack_damage"));
	const FName Spell(TEXT("spell_damage"));
	FString Name;
	if (Stats.Num() == 2 && Stats.Contains(Attack) && Stats.Contains(Spell))
	{
		Name = TEXT("attack/spell damage");
	}
	else
	{
		TArray<FString> Words;
		for (const FName& Stat : Stats)
		{
			Words.Add(Stat.ToString().Replace(TEXT("_"), TEXT(" ")));
		}
		Name = FString::Join(Words, TEXT("/"));
	}
	// A ROW WITH NO CAP SHOWS ITS COUNT ALONE, "attack/spell damage 6" and not "6/0". Traps layer 3, ruled 2026-10-21
	// (M4 (a)): "Each trap triggered in the last 10 seconds" names no cap.
	const FString Count = Cap > 0 ? FString::Printf(TEXT("%d/%d"), Held, Cap) : FString::Printf(TEXT("%d"), Held);
	return FString::Printf(TEXT("%s %s%s"), *Name, *Count,
						   bConsecutiveHits ? TEXT(" (hits in a row)") : TEXT(""));
}

FString UCataclysmSkillBar::StoredDamageLine(float Stored)
{
	if (Stored <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Next melee +%d"),
						   FMath::Max(1, FMath::RoundToInt(Stored)));
}

FString UCataclysmSkillBar::StoredAttackDamageLine(float Stored, const TCHAR* From)
{
	if (Stored <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Next attack +%d (%s)"),
						   FMath::Max(1, FMath::RoundToInt(Stored)), From);
}

FString UCataclysmSkillBar::NextSpellCooldownLine(float Seconds)
{
	if (Seconds <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Next spell cooldown -%.1fs"), Seconds);
}

FString UCataclysmSkillBar::NthEntry(ECataclysmEveryNth Kind, int32 Count,
									int32 EveryNth)
{
	const TCHAR* Name = Kind == ECataclysmEveryNth::HitTaken ? TEXT("Hit taken")
		: Kind == ECataclysmEveryNth::SpellCast ? TEXT("Spell")
		: Kind == ECataclysmEveryNth::Attack ? TEXT("Attack")
		: nullptr;
	return Name ? FString::Printf(TEXT("%s %d/%d"), Name, Count, EveryNth) : FString();
}

FString UCataclysmSkillBar::FollowThroughLine(float SecondsLeft)
{
	if (SecondsLeft <= 0.0f)
	{
		return FString();
	}
	return FString::Printf(TEXT("Follow Through %ds"),
						   FMath::Max(1, FMath::CeilToInt(SecondsLeft)));
}

FString UCataclysmSkillBar::NextUseLine(float SkillPercent, int32 SkillCount,
									   float AttackPercent, int32 AttackCount,
									   float EffectivenessPercent,
									   const TArray<FString>& OwnStacks)
{
	const auto Entry = [](const TCHAR* Kind, float Percent, int32 Count)
	{
		FString Text = FString::Printf(TEXT("Next %s +%d%%"), Kind,
									   FMath::RoundToInt(Percent));
		if (Count > 1)
		{
			Text += FString::Printf(TEXT(" (%d)"), Count);
		}
		return Text;
	};

	TArray<FString> Entries;
	if (SkillCount > 0)
	{
		Entries.Add(Entry(TEXT("skill"), SkillPercent, SkillCount));
	}
	if (AttackCount > 0)
	{
		Entries.Add(Entry(TEXT("attack"), AttackPercent, AttackCount));
	}
	if (EffectivenessPercent > 0.0f)
	{
		Entries.Add(FString::Printf(TEXT("Next skill %d%% effectiveness"),
									 FMath::RoundToInt(EffectivenessPercent)));
	}
	Entries.Append(OwnStacks);
	return FString::Join(Entries, TEXT("   "));
}

FString UCataclysmSkillBar::FervourTextFor(const FCataclysmSkillBarSlot& Slot)
{
	if (!Slot.bFilled || !Slot.bShortOfFervour)
	{
		return FString();
	}
	return FString::Printf(TEXT("%s needs %d Fervour"), *NameForEmptySlot(Slot.Slot),
						   FMath::CeilToInt(Slot.FervourCost));
}

const TCHAR* const UCataclysmSkillBar::GadgetPressRule =
	TEXT("Press again to place another while you can pay for it and your Fervour can hold it; otherwise every gadget "
		 "moves to where you aim, at no cost.");

float UCataclysmSkillBar::CooldownLengthFor(const UCataclysmGameplayAbility& Ability,
											 const UAbilitySystemComponent* Abilities)
{
	const float Base = Ability.ReservesAsAnAura(Abilities) ? 0.0f : Ability.BaseCooldownFor(Abilities);
	return Base > 0.0f ? UCataclysmGameplayAbility::CooldownAfterReduction(Abilities, Base, Ability.SkillTagsForStats())
					   : 0.0f;
}

float UCataclysmSkillBar::AuraReserveFor(const UCataclysmGameplayAbility& Ability,
										  const UAbilitySystemComponent* Abilities)
{
	const UCataclysmAuraSkill* Aura = Cast<UCataclysmAuraSkill>(&Ability);
	return Ability.ReservesAsAnAura(Abilities) || (Aura && Aura->Reserves(Abilities)) ? Ability.ManaReservationFor(Abilities)
																					  : 0.0f;
}

float UCataclysmSkillBar::UseTimeSecondsFor(const UCataclysmGameplayAbility& Ability,
											 const UAbilitySystemComponent* Abilities, float CooldownLength)
{
	// NOT THE BASIC ATTACK NOR AN AURA, and not a skill that waits a cooldown, which its line states instead.
	const ECataclysmAbilitySlot Designed = Ability.GetDesignedSlot();
	const UCataclysmAbilitySystemComponent* Swinging = Cast<const UCataclysmAbilitySystemComponent>(Abilities);
	if (CooldownLength > 0.0f || !Swinging || Designed == ECataclysmAbilitySlot::BasicAttack
		|| Designed == ECataclysmAbilitySlot::Aura || Ability.ReservesAsAnAura(Abilities))
	{
		return 0.0f;
	}
	return UCataclysmBasicAttack::SecondsBetweenSwingsForTags(Swinging, Ability.SkillTagsForStats())
		* Ability.GetUseTime();
}

FString UCataclysmSkillBar::AilmentLineFor(const UCataclysmSkillTemplate& Skill, const UAbilitySystemComponent* Abilities)
{
	if (!Abilities)
	{
		return FString();
	}
	// AS THE CHARACTER'S ROWS LEAVE IT NOW, asked of the character handed in: a skill made for a tooltip has no holder.
	const FCataclysmSkillShapeParams Now = Skill.CurrentParams(Abilities->AbilityActorInfo.Get());

	// A FIGURE WITHOUT ITS EMPTY DECIMALS: 145, 1.45, 2.5.
	auto Figure = [](float Value, float Steps) { return FString::SanitizeFloat(FMath::RoundToFloat(Value * Steps) / Steps, 0); };
	TArray<const FCataclysmAilmentKind*> Named;
	TArray<FString> Parts;
	auto Add = [&](const FCataclysmAilmentKind* Kind, float RowChance, float RowMagnitude)
	{
		// ONE PART FOR EACH AILMENT, the first way the skill lays it.
		if (!Kind || Named.Contains(Kind))
		{
			return;
		}
		Named.Add(Kind);
		const float Own = UCataclysmAilments::OwnChance(Abilities, *Kind, Skill.SkillTags);
		float Chance = 0.0f;
		float Strength = 1.0f;
		UCataclysmAilments::StatedApplication(RowChance, Own, RowMagnitude, Chance, Strength);
		FString Part = FString::Printf(TEXT("%s: %s%% chance"), Kind->Ailment, *Figure(RowChance + Own, 10.0f));
		if (!FMath::IsNearlyEqual(Strength, 1.0f, 0.005f))
		{
			Part += FString::Printf(TEXT(", %sx strength"), *Figure(Strength, 100.0f));
		}
		Parts.Add(Part);
	};
	auto InARow = [](const FString& Written) -> const FCataclysmAilmentKind*
	{
		return Written.IsEmpty() ? nullptr : UCataclysmAilments::KindNamedInASkillRow(Written);
	};
	Add(Now.bBurns || Now.bBurnsAttackers ? UCataclysmAilments::KindNamed(TEXT("Burn")) : nullptr, 100.0f, 1.0f);
	Add(InARow(Now.Ailment), Now.AilmentChancePercent, Now.AilmentMagnitude);
	Add(InARow(Now.TrapAilment), 100.0f, Now.TrapAilmentMagnitude > 0.0f ? Now.TrapAilmentMagnitude : 1.0f);
	Add(InARow(Now.GroundAilment), 100.0f, 1.0f);
	Add(InARow(Now.OnDeathAilment), 100.0f, Now.OnDeathAilmentMagnitude > 0.0f ? Now.OnDeathAilmentMagnitude : 1.0f);
	return FString::Join(Parts, TEXT("; "));
}

FString UCataclysmSkillBar::CostLineFor(const FCataclysmSkillBarSlot& Slot)
{
	if (!Slot.bFilled)
	{
		return FString();
	}
	// UP, AS "needs 50 Fervour" ROUNDS, less a hair so a figure a float holds as 14.0000001 still reads 14.
	auto Whole = [](float Value) { return FMath::CeilToInt(Value - 0.001f); };
	// A SKILL GADGET'S PLACING COSTS NOTHING: its line is what each gadget reserves, and the gadget rule (V5g, G6).
	if (Slot.bIsASkillGadget)
	{
		return FString::Printf(TEXT("Each gadget reserves %d Fervour. %s"), Whole(Slot.ReserveEach), GadgetPressRule);
	}
	TArray<FString> Costs;
	if (Slot.FervourCost > 0.0f)
	{
		// AND WHAT OF IT A USE NOW WOULD PAY FOR WITH HEALTH, Sanguine Ledger: "50 Fervour (30 of it as 30% of current health)".
		const FString AsHealth = Slot.FervourPaidFromHealth > 0.0f
			? FString::Printf(TEXT(" (%d of it as %d%% of current health)"), Whole(Slot.FervourPaidFromHealth),
							  Whole(Slot.FervourPaidFromHealth * UCataclysmGameplayAbility::HealthPercentForEachFervourShort))
			: FString();
		Costs.Add(FString::Printf(TEXT("%d Fervour%s"), Whole(Slot.FervourCost), *AsHealth));
	}
	if (Slot.HealthCostPercent > 0.0f)
	{
		Costs.Add(FString::Printf(TEXT("%d%% of current health"), Whole(Slot.HealthCostPercent)));
	}
	else if (Slot.ManaCost > 0.0f)
	{
		Costs.Add(FString::Printf(TEXT("%d %s"), Whole(Slot.ManaCost),
								  Slot.bCostPaidFromHealth ? TEXT("health") : TEXT("mana")));
	}
	FString Line = Costs.IsEmpty() ? FString(TEXT("Costs nothing."))
								   : FString::Printf(TEXT("Costs %s."), *FString::Join(Costs, TEXT(" and ")));
	if (Slot.CooldownLength > 0.0f)
	{
		FString Seconds = FString::Printf(TEXT("%.1f"), Slot.CooldownLength);
		Seconds.RemoveFromEnd(TEXT(".0"));
		Line += FString::Printf(TEXT(" %s s cooldown"), *Seconds);
		if (Slot.MaxCharges > 1)
		{
			Line += FString::Printf(TEXT(", %d charges"), Slot.MaxCharges);
		}
		Line += TEXT(".");
	}
	else if (Slot.UseTimeSeconds > 0.0f)
	{
		// A HEAVY SINCE 2026-12-16: NO COOLDOWN, AND ITS USE TIME IS ITS WAIT, to two places, as a use of 0.80 s and one of
		// 0.89 s differ.
		FString Seconds = FString::Printf(TEXT("%.2f"), Slot.UseTimeSeconds);
		Line += FString::Printf(TEXT(" No cooldown; each use takes %s s."), *Seconds);
	}
	else
	{
		Line += TEXT(" No cooldown.");
	}
	// AND WHAT A TOGGLED AURA HOLDS WHILE ON, rounded up as the costs are. Ruled 2026-11-27.
	if (Slot.AuraReserves > 0.0f)
	{
		Line += FString::Printf(TEXT(" Reserves %d %s while on."), Whole(Slot.AuraReserves),
								Slot.bCostPaidFromHealth ? TEXT("health") : TEXT("mana"));
	}
	// AND WHAT EACH THING IT MAKES RESERVES, rounded up as the costs are. Issue #2802.
	if (Slot.ReserveEach > 0.0f)
	{
		Line += FString::Printf(TEXT(" Each %s reserves %d Fervour."),
								Slot.ReserveNoun.IsEmpty() ? TEXT("minion") : *Slot.ReserveNoun, Whole(Slot.ReserveEach));
	}
	// AND THE GADGET RULE, for a War deployable that places a gadget (V5g, G6).
	if (Slot.bPressPlacesAGadget)
	{
		Line += FString::Printf(TEXT(" %s"), GadgetPressRule);
	}
	return Line;
}

void UCataclysmSkillBar::StateWhatEachReserves(FCataclysmSkillBarSlot& Box, const UCataclysmGameplayAbility* Making,
											   const AActor* For)
{
	if (const UCataclysmSummonSkill* Maker = Cast<UCataclysmSummonSkill>(Making))
	{
		Box.ReserveEach = Maker->FervourReserveOfOne(For);
		Box.ReserveNoun = ReserveNounFor(*Maker);
	}
	// AND A WAR DEPLOYABLE'S, which the pop-up did not name until V5g (ruled G6): "gadget" for a set of gadgets, "trap"
	// for a set of traps, "machine" for a set of both, and the gadget rule when the set holds a gadget.
	else if (const UCataclysmDeployableSkill* Deployer = Cast<UCataclysmDeployableSkill>(Making))
	{
		Box.ReserveEach = Deployer->FervourReserveOfOne(For);
		bool bAnyGadget = false;
		bool bAnyTrap = false;
		for (const FCataclysmMinionSpawn& Kind : Deployer->Params.Minions)
		{
			if (Kind.Count <= 0)
			{
				continue;
			}
			(ACataclysmMinion::TypeIsAGadget(Kind.Type) ? bAnyGadget : bAnyTrap) = true;
		}
		Box.ReserveNoun = bAnyGadget && bAnyTrap ? TEXT("machine") : bAnyGadget ? TEXT("gadget") : TEXT("trap");
		Box.bPressPlacesAGadget = bAnyGadget;
	}
}

FString UCataclysmSkillBar::ReserveNounFor(const UCataclysmSummonSkill& Skill)
{
	if (Skill.Params.bPossess)
	{
		return TEXT("thrall");
	}
	return Skill.Params.Minions.IsEmpty() || Skill.Params.Minions[0].Type.IsEmpty()
		? FString(TEXT("minion"))
		: Skill.Params.Minions[0].Type.ToLower();
}

FString UCataclysmSkillBar::SkillGadgetName()
{
	return TEXT("Gadget");
}

FString UCataclysmSkillBar::SkillGadgetTextFor(const FCataclysmSkillBarSlot& Slot)
{
	return Slot.bIsASkillGadget && Slot.bSkillGadgetCastsNothing ? FString(TEXT("Gadget casts nothing")) : FString();
}

FString UCataclysmSkillBar::SkillTrapName()
{
	return TEXT("Trap");
}

FString UCataclysmSkillBar::SkillTrapTextFor(const FCataclysmSkillBarSlot& Slot)
{
	if (!Slot.bIsASkillTrap)
	{
		return FString();
	}
	return Slot.bSkillTrapCastsNothing
		? FString(TEXT("Trap casts nothing"))
		: FString::Printf(TEXT("Traps %d"), Slot.SkillTrapsStanding);
}

FString UCataclysmSkillBar::BasicGadgetTextFor(bool bConverted, bool bCastsNothing, bool bPlaced,
											   float RemainingSeconds)
{
	if (!bConverted)
	{
		return FString();
	}
	if (bCastsNothing)
	{
		return TEXT("Basic gadget casts nothing");
	}
	if (!bPlaced)
	{
		return TEXT("Basic gadget: click an enemy to place");
	}
	const FString Wait = CooldownTextFor(RemainingSeconds);
	return Wait.IsEmpty() ? FString(TEXT("Basic gadget ready")) : FString::Printf(TEXT("Basic gadget %ss"), *Wait);
}

FString UCataclysmSkillBar::BasicGadgetTextOf(const AActor* Player)
{
	// ASKED THE WAY THE CLICK ASKS, `SlotIsASkillGadget`, so the line and the click cannot disagree.
	const UCataclysmAbilitySystemComponent* Converting = Player
		? Cast<const UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player))
		: nullptr;
	const ECataclysmAbilitySlot Basic = ECataclysmAbilitySlot::BasicAttack;
	// AND NOT FOR A BASIC ATTACK CONVERTED BOTH WAYS, WHOSE CLICK PLACES A TRAP (T17): the trap's line is drawn instead.
	if (!Converting || !Converting->SlotIsASkillGadget(Basic) || Converting->SlotIsASkillTrap(Basic))
	{
		return FString();
	}
	const UCataclysmWeaponSlotsComponent* Held = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	const FCataclysmWeaponSkill* Row = Held
		? Held->GetAvailableSkills().FindByPredicate(
			  [Basic](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Basic; })
		: nullptr;
	const bool bCastsNothing = !Row || !ACataclysmMinion::SkillGadgetMayCast(*Row)
		|| UCataclysmBasicAttack::SecondsBetweenSwingsFor(Converting) <= 0.0f;
	float Remaining = 0.0f;
	float Duration = 0.0f;
	const ACataclysmMinion* Standing = Converting->SkillGadgetIn(Basic);
	if (Standing)
	{
		Standing->SkillGadgetClock(Remaining, Duration);
	}
	return BasicGadgetTextFor(/*bConverted=*/true, bCastsNothing, Standing != nullptr, Remaining);
}

FString UCataclysmSkillBar::BasicTrapTextFor(bool bConverted, bool bCastsNothing, float RemainingSeconds,
											 int32 TrapsStanding)
{
	if (!bConverted)
	{
		return FString();
	}
	if (bCastsNothing)
	{
		return TEXT("Basic trap casts nothing");
	}
	const FString Wait = CooldownTextFor(RemainingSeconds);
	return Wait.IsEmpty()
		? FString::Printf(TEXT("Basic trap ready, traps %d"), TrapsStanding)
		: FString::Printf(TEXT("Basic trap %ss, traps %d"), *Wait, TrapsStanding);
}

FString UCataclysmSkillBar::BasicTrapTextOf(const AActor* Player)
{
	// ASKED THE WAY THE CLICK ASKS, `SlotIsASkillTrap`, and timed by the clock the click is refused by, so the line and
	// the click cannot disagree. Ruled 2026-10-21 (traps layer 2, L2).
	const UCataclysmAbilitySystemComponent* Converting = Player
		? Cast<const UCataclysmAbilitySystemComponent>(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player))
		: nullptr;
	const ECataclysmAbilitySlot Basic = ECataclysmAbilitySlot::BasicAttack;
	if (!Converting || !Converting->SlotIsASkillTrap(Basic))
	{
		return FString();
	}
	const UCataclysmWeaponSlotsComponent* Held = Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
	const FCataclysmWeaponSkill* Row = Held
		? Held->GetAvailableSkills().FindByPredicate(
			  [Basic](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Basic; })
		: nullptr;
	const bool bCastsNothing = !Row || !ACataclysmMinion::SkillGadgetMayCast(*Row)
		|| UCataclysmBasicAttack::SecondsBetweenSwingsFor(Converting) <= 0.0f;
	return BasicTrapTextFor(/*bConverted=*/true, bCastsNothing, Converting->BasicSkillTrapSecondsLeft(),
							ACataclysmMinion::SkillTrapsOf(Player).Num());
}

FString UCataclysmSkillBar::LockedNotice()
{
	// BASIC ATTACKS ARE NAMED BECAUSE THEY STILL WORK. The bar draws no box for
	// that slot -- `SlotsShown` leaves it out, because it has no key and no
	// cooldown -- so the one thing a silenced player can still do is the one
	// thing nothing on the bar shows. Saying it here is the only place it gets
	// said.
	return TEXT("SKILLS LOCKED -- BASIC ATTACKS STILL WORK");
}

FLinearColor UCataclysmSkillBar::TintFor(const FCataclysmSkillBarSlot& Slot)
{
	if (!Slot.bFilled)
	{
		return UCataclysmCombatOverlay::ColourFromHex(EmptyHex);
	}

	// LOCKED IS SHOWN BEFORE UNPAYABLE, and the order matters for the same kind
	// of reason the next one gives. A locked skill is refused at every mana
	// level, so the lock is the fact that decides whether the box can be used;
	// paying for it would change nothing. The reverse order would tell a silenced
	// player to go and find mana.
	if (Slot.bLocked)
	{
		return UCataclysmCombatOverlay::ColourFromHex(LockedHex);
	}

	// UNAFFORDABLE IS SHOWN BEFORE THE WAIT, and the order matters. A skill that
	// is both waiting and unpayable will be unpayable for longer than it waits,
	// so that is the fact worth showing; the wait draws its own sweep over the
	// top of whichever colour this is.
	if (!Slot.bAffordable)
	{
		return UCataclysmCombatOverlay::ColourFromHex(UnaffordableHex);
	}

	return UCataclysmCombatOverlay::ColourFromHex(ReadyHex);
}

FLinearColor UCataclysmSkillBar::PictureTintFor(const FCataclysmSkillBarSlot& Slot)
{
	if (Slot.bLocked)
	{
		return FLinearColor(LockedPictureShare, LockedPictureShare, LockedPictureShare, 1.0f);
	}
	return Slot.bAffordable ? FLinearColor::White : UCataclysmCombatOverlay::ColourFromHex(UnaffordablePictureHex);
}

bool UCataclysmSkillBar::Enabled()
{
	return CVarCataclysmShowSkillBar.GetValueOnAnyThread() != 0;
}

float UCataclysmSkillBar::AuraBreathAt(const double Seconds)
{
	const float Up = 0.5f + 0.5f * static_cast<float>(FMath::Cos(UE_DOUBLE_TWO_PI * FMath::Fmod(Seconds, AuraBreathSeconds) / AuraBreathSeconds));
	return FMath::Lerp(AuraBreathLeast, 1.0f, Up);
}

FLinearColor UCataclysmSkillBar::AuraBorderColour(const FLinearColor& Primary)
{
	const float Light = 0.2126f * Primary.R + 0.7152f * Primary.G + 0.0722f * Primary.B;
	const float White = Light >= AuraColourLeastLight ? 0.0f : (AuraColourLeastLight - Light) / (1.0f - Light);
	FLinearColor Out = FMath::Lerp(Primary, FLinearColor::White, White);
	Out.A = 1.0f;
	return Out;
}

TArray<FCataclysmBoxGlowPart> UCataclysmSkillBar::AuraBorderFor(const FVector2D& Origin, const float Scale, const double Seconds)
{
	TArray<FCataclysmBoxGlowPart> Parts;
	// A CLOSED RING `Deep` THICK WHOSE OUTER EDGE LIES `Out` OUTSIDE THE BOX. The upper and lower strips have the corners, so
	// that a strip seen through is nowhere drawn twice.
	const auto Ring = [&](const float Out, const float Deep, const float Strength)
	{
		const FVector2D Min = Origin - FVector2D(Out * Scale, Out * Scale);
		const FVector2D Max = Origin + FVector2D((BoxSizePx + Out) * Scale, (BoxSizePx + Out) * Scale);
		const double D = Deep * Scale;
		Parts.Add({FBox2D(Min, FVector2D(Max.X, Min.Y + D)), Strength});
		Parts.Add({FBox2D(FVector2D(Min.X, Max.Y - D), Max), Strength});
		Parts.Add({FBox2D(FVector2D(Min.X, Min.Y + D), FVector2D(Min.X + D, Max.Y - D)), Strength});
		Parts.Add({FBox2D(FVector2D(Max.X - D, Min.Y + D), FVector2D(Max.X, Max.Y - D)), Strength});
	};
	const float Breath = AuraBreathAt(Seconds);
	Ring(AuraBorderPx, AuraBorderPx, Breath);
	const int32 Rings = FMath::RoundToInt(AuraGlowPx);
	for (int32 Inward = 0; Inward < Rings; ++Inward)
	{
		Ring(static_cast<float>(-Inward), 1.0f, Breath * 0.6f * (1.0f - static_cast<float>(Inward) / Rings));
	}
	return Parts;
}

TArray<FCataclysmSkillBarSlot> UCataclysmSkillBar::Read(const AActor* Player, bool bWithThePopupsFacts)
{
	TArray<FCataclysmSkillBarSlot> Bar;
	if (!Player)
	{
		return Bar;
	}

	const UAbilitySystemComponent* Abilities =
		UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Player);

	// WHICH POOL PAYS IS ASKED ONCE FOR THE WHOLE BAR rather than per slot,
	// because every box is asking the same character the same question and the
	// answer cannot change between two boxes of one frame. It is the question
	// the cast asks, so a character whose mana pool became health is shown what
	// it can pay from health. Issue #1910.
	const FGameplayAttribute Pool = UCataclysmGameplayAbility::CostPool(Abilities);

	const ACataclysmPlayerController* Controller = CataclysmSkillBarControllerOf(Player);

	for (const ECataclysmAbilitySlot Slot : SlotsShown())
	{
		FCataclysmSkillBarSlot Box;
		Box.Slot = Slot;

		if (Controller)
		{
			Box.Key = KeyTextFor(
				Controller->KeyForAbilitySlot(CataclysmAbilitySlots::Tag(Slot)));
		}

		const UCataclysmGameplayAbility* Ability =
			CataclysmSkillBarAbilityIn(Abilities, Slot);

		if (!Ability)
		{
			// AN EMPTY SLOT STILL GETS A BOX. See `Read` in the header: the bar
			// must not change width when a weapon is swapped.
			Box.Name = NameForEmptySlot(Slot);
			Bar.Add(Box);
			continue;
		}

		Box.bFilled = true;
		Box.Name = Ability->DisplayedName();
		if (bWithThePopupsFacts)
		{
			Box.Description = Ability->DisplayedDescription(); // The skill's written description. Issue #1193.
			Box.TagsLine = FCataclysmTagWords::LineFor(Ability->SkillTagsForStats());
			const UCataclysmSkillTemplate* const Laying = Cast<UCataclysmSkillTemplate>(Ability);
			Box.AilmentText = Laying ? AilmentLineFor(*Laying, Abilities) : FString();
		}
		if (Box.Name.IsEmpty())
		{
			Box.Name = NameForEmptySlot(Slot);
		}

		// ITS PICTURE, by its row. Read before a conversion below, which changes the name and not the skill. 2026-12-24.
		if (const UCataclysmSkillTemplate* Drawn = Cast<UCataclysmSkillTemplate>(Ability))
		{
			Box.PicturePath = FCataclysmSkillPictures::PathForRow(Drawn->SkillRow);
		}

		// WHAT THIS CHARACTER PAYS, NOT WHAT THE SLOT STATES. Issue #1815. The
		// box shows this number and greys itself out by it, so a bar left on
		// `GetManaCost` would show a price the cast does not charge -- and would
		// grey out a skill a row had made free.
		Box.ManaCost = Ability->ManaCostFor(Abilities);

		// AND ITS LEVEL, for a skill that levels: the player's own skill, not its basic attack. Issue #2764.
		const FName LevelledRow = UCataclysmSkillLevels::RowThatLevels(Ability);
		if (const ACataclysmPlayerState* Holder = LevelledRow.IsNone() ? nullptr
																		: UCataclysmSkillLevels::PlayerHolding(Ability))
		{
			const double Earned = Holder->GetSkillExperience(LevelledRow);
			Box.SkillLevel = Holder->SkillLevelOf(LevelledRow);
			Box.SkillLevelFraction = UCataclysmSkillLevels::FractionFor(Earned, Holder->GetCharacterLevel());
			if (bWithThePopupsFacts)
			{
				Box.SkillLevelText = UCataclysmSkillLevels::TextFor(Earned, Holder->GetCharacterLevel());
			}
		}

		// `CanAfford` says why a character with no pool to read yet can afford
		// everything, which is issue #653.
		//
		// AND A SKILL WHOSE COST IS PAID IN HEALTH INSTEAD IS AFFORDABLE, the same
		// answer `UCataclysmGameplayAbility::CheckCost` gives. Issues #1820 and
		// #41: the dungeon floor rule `Famine_Desperate_Measures` moves the cost
		// onto current health below 10% mana, which is exactly when a mana check
		// alone would grey the box out.
		Box.bAffordable = Ability->ManaCostPaidAsHealthPercent(Abilities) > 0.0f
			|| CanAfford(Abilities, Pool, Box.ManaCost);

		// AND THE FERVOUR, THE SAME QUESTION `CheckCost` ASKS FIRST. Issue #1478.
		Box.FervourCost = Ability->FervourCostFor(Abilities);
		Box.FervourPaidFromHealth = Ability->FervourShortfallPaidFromHealth(Abilities, Box.FervourCost);
		// AND THE REST OF WHAT THE POP-UP'S COST LINE NAMES, from the press's own functions. Issue #2801.
		if (bWithThePopupsFacts)
		{
			Box.bCostPaidFromHealth = Pool == UCataclysmVitalAttributeSet::GetHealthAttribute();
			Box.HealthCostPercent = Ability->ManaCostPaidAsHealthPercent(Abilities);
			Box.CooldownLength = CooldownLengthFor(*Ability, Abilities);
			// AND A SKILL WITH NO COOLDOWN, ITS USE TIME, as the skill assignment screen states it: a Heavy since 2026-12-16.
			Box.UseTimeSeconds = UseTimeSecondsFor(*Ability, Abilities, Box.CooldownLength);
		}
		// AND WHAT EACH THING IT MAKES HOLDS BACK, at its level now. Issue #2802: a level lowers a reserve, so the
		// description's own fixed figure cannot say it.
		if (bWithThePopupsFacts)
		{
			StateWhatEachReserves(Box, Ability);
		}
		Box.bShortOfFervour = Box.FervourPaidFromHealth <= 0.0f
			&& !UCataclysmGameplayAbility::FervourCovers(Abilities, Box.FervourCost);
		Box.bAffordable = Box.bAffordable && !Box.bShortOfFervour;

		// AND A TOGGLED AURA'S RESERVATION, the question its own `CheckCost` asks. Ruled 2026-11-27: switching it on
		// costs nothing and needs room, so an aura that is off and does not fit is greyed out as an unaffordable press
		// is. One already on holds its own and is not asked: its next press switches it off. A BUFF A ROW HOLDS AS AN AURA
		// (Burning Wrath's, DEM-GAX-P-5) is asked the same, since 2026-12-23: its press was refused for want of room while
		// its box showed it as ready.
		Box.AuraReserves = AuraReserveFor(*Ability, Abilities);
		if (Box.AuraReserves > 0.0f)
		{
			if (const UCataclysmAuraSkill* Aura = Cast<UCataclysmAuraSkill>(Ability))
			{
				const bool bOn = Aura->IsInstantiated() && Aura->IsHeld();
				Box.bAffordable = Box.bAffordable && (bOn || Aura->HasRoomToReserve(Abilities));
			}
			else if (const UCataclysmSelfBuffSkill* Buff = Cast<UCataclysmSelfBuffSkill>(Ability))
			{
				Box.bAffordable = Box.bAffordable && (Buff->IsHeldAsAura() || Buff->HasRoomToHoldAsAnAura(Abilities));
			}
		}

		// AND WHETHER IT IS AN AURA THAT IS ON until a press ends it: the box gets its border. Not one that ends by itself, nor
		// a buff that does. 2026-12-24.
		const UCataclysmAuraSkill* const AuraSkill = Cast<UCataclysmAuraSkill>(Ability);
		const UCataclysmSelfBuffSkill* const BuffSkill = Cast<UCataclysmSelfBuffSkill>(Ability);
		if (Ability->IsInstantiated() && Ability->IsActive()
			&& ((AuraSkill && AuraSkill->IsHeld() && AuraSkill->Params.Duration <= 0.0f) || (BuffSkill && BuffSkill->IsHeldAsAura())))
		{
			FLinearColor Primary = FLinearColor::White;
			FLinearColor Secondary;
			UCataclysmElementVisuals::ColoursFor(CastChecked<UCataclysmSkillTemplate>(Ability)->TypeItsEffectsAreDrawnAs(),
												 Primary, Secondary);
			Box.bAuraOn = true;
			Box.AuraColour = AuraBorderColour(Primary);
		}

		// THE LOCK IS ASKED PER BOX, WITH THIS SKILL'S OWN TAGS. Issue #1810.
		// Unlike mana above, this is not one answer for the character:
		// `StatForSkill` scopes each modifier by the tags it is given, which is
		// what lets one stat serve both an enchantment that locks the Movement
		// slot and a dungeon rule that locks everything. Asking once with an
		// empty container would draw those two the same, and the first is what
		// the two rows in `game/Data/EnchantmentEffects.csv` do today.
		//
		// THE SAME CALL THE REFUSAL MAKES, deliberately.
		// `UCataclysmSkillTemplate::CanActivateAbility` asks
		// `StatForSkill(LockedStat, SkillTags, 0.0f) > 0.0f`; a bar that decided
		// it some other way would eventually disagree with the game.
		//
		// A FALLBACK OF ZERO MEANS AN UNKNOWN CHARACTER IS NOT LOCKED, matching
		// that refusal's own fallback and for its reason: a player's ability
		// system has no stat line before its first refresh, and greying out every
		// box for those frames would look like the fault this change is fixing.
		if (const UCataclysmSkillTemplate* Skill = Cast<UCataclysmSkillTemplate>(Ability))
		{
			if (const UCataclysmAbilitySystemComponent* Cataclysm =
					Cast<const UCataclysmAbilitySystemComponent>(Abilities))
			{
				Box.bLocked = IsLocked(Cataclysm->StatForSkill(
					FName(UCataclysmSkillSlots::LockedStat), Skill->SkillTags, 0.0f));

				// AND LOCKED WHILE "YOU CANNOT USE THE SAME SKILL TWICE IN A ROW" REFUSES IT (D1-2, the new-code
				// drawbacks' slice 1, 2026-12-18), by the function the refusal itself asks, so the two cannot disagree.
				// The skill is the granted instance (see `CataclysmSkillBarAbilityIn`), which knows its own handle.
				Box.bLocked = Box.bLocked
					|| Skill->RefusedAsTheSameSkillTwice(Cataclysm, Skill->GetCurrentAbilitySpecHandle());

				// AND LOCKED WHILE THE VOID'S ENEMY MODIFIERS LEAVE ONLY THE BASIC ATTACK, by the function the refusal
				// asks. The basic attack's own box is not: it still works. 2026-12-22.
				Box.bLocked = Box.bLocked
					|| (Slot != ECataclysmAbilitySlot::BasicAttack
						&& FCataclysmVoidModifiers::OnlyTheBasicAttackFor(Cataclysm->GetAvatarActor()));
			}
		}

		// THE USES HELD, ASKED THE WAY THE REFUSAL ASKS. Issue #1833, skill
		// charges: `UCataclysmGameplayAbility::CheckCooldown` refuses at nought
		// from `SkillChargesHeld` with the skill's own tags.
		if (const UCataclysmAbilitySystemComponent* Cataclysm =
				Cast<const UCataclysmAbilitySystemComponent>(Abilities))
		{
			Box.MaxCharges = Cataclysm->SkillChargesMaximum(Ability->SkillTagsForStats());
			Box.Charges = Cataclysm->SkillChargesHeld(Slot, Ability->SkillTagsForStats());

			// AND THE WISPS IT HOLDS, for a skill whose rows bank them (DTH-WND-P-7), asked as the curse asks when it is
			// laid: the stat with the skill's tags.
			Box.BankedMost = FMath::Max(0, FMath::FloorToInt(Cataclysm->StatForSkill(
				FName(UCataclysmSkillTemplate::SnareBankedWispsMostStat), Ability->SkillTagsForStats(), 0.0f)
				+ KINDA_SMALL_NUMBER));
			Box.Banked = Box.BankedMost > 0 ? UCataclysmWispBank::HeldBy(Player) : 0;
		}

		const FGameplayTag CooldownTag = UCataclysmSkillSlots::CooldownTag(Slot);
		if (Abilities && CooldownTag.IsValid())
		{
			const FGameplayEffectQuery Query =
				FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(
					FGameplayTagContainer(CooldownTag));

			// LONGEST WAIT WINS. There is normally exactly one cooldown effect
			// per slot, but nothing in the ability system forbids two, and a bar
			// that showed the shorter of them would say a skill was ready while
			// it was refused.
			for (const TPair<float, float>& Wait :
					Abilities->GetActiveEffectsTimeRemainingAndDuration(Query))
			{
				if (Wait.Key > Box.CooldownRemaining)
				{
					Box.CooldownRemaining = Wait.Key;
					Box.CooldownDuration = Wait.Value;
				}
			}
		}

		// AND A THROWN WEAPON STILL IN THE WOUND IS A WAIT, BY THE SAME RULE: the longest wins. Gravepoint's skill
		// enchantment (DTH-DAG-H-6, 2026-12-12), "cannot be used again until it returns 4 seconds later". Asked as the
		// refusal asks, `UCataclysmStrikeSkill::LodgedSecondsLeft`, so the bar and the key cannot disagree.
		if (const UCataclysmStrikeSkill* Strike = Cast<UCataclysmStrikeSkill>(Ability))
		{
			const float Lodged = Strike->LodgedSecondsLeft();
			if (Lodged > Box.CooldownRemaining)
			{
				Box.CooldownRemaining = Lodged;
				Box.CooldownDuration = Strike->LodgedForSeconds;
			}
		}

		// AND A SLOT CONVERTED INTO A SKILL GADGET SAYS SO, AND SWEEPS WITH THE GADGET'S CLOCK. Ruled 2026-10-16
		// (S14). Asked the way the press asks, `SlotIsASkillGadget`, so the bar and the key cannot disagree. Last, so
		// it replaces the name and the player's cooldown read above: the player no longer casts the skill, so that
		// cooldown never runs. Placing costs nothing, so the box is affordable whatever the skill costs; the lock read
		// above stays, because it refuses the gadget's cast. Before the gadget is placed or casts, no sweep.
		if (const UCataclysmAbilitySystemComponent* Converting =
				Cast<const UCataclysmAbilitySystemComponent>(Abilities))
		{
			if (Converting->SlotIsASkillGadget(Slot) && !Converting->SlotIsASkillTrap(Slot))
			{
				Box.bIsASkillGadget = true;
				Box.bPressPlacesAGadget = true;
				Box.ReserveEach = ACataclysmMinion::SkillGadgetReserveFor(Player, Slot);
				Box.ReserveNoun = TEXT("gadget");
				Box.Name = SkillGadgetName();
				Box.bAffordable = true;
				Box.bShortOfFervour = false;
				Box.Charges = 1;
				Box.MaxCharges = 1;
				Box.CooldownRemaining = 0.0f;
				Box.CooldownDuration = 0.0f;
				if (const ACataclysmMinion* Standing = Converting->SkillGadgetIn(Slot))
				{
					Standing->SkillGadgetClock(Box.CooldownRemaining, Box.CooldownDuration);
				}
				const UCataclysmWeaponSlotsComponent* Held =
					Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
				const FCataclysmWeaponSkill* Row = Held
					? Held->GetAvailableSkills().FindByPredicate(
						  [Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; })
					: nullptr;
				Box.bSkillGadgetCastsNothing = !Row || !ACataclysmMinion::SkillGadgetMayCast(*Row);
			}

			// AND A SLOT CONVERTED INTO A SKILL TRAP SAYS SO, AND COUNTS ITS TRAPS. Ruled 2026-10-19 (M7, T12). Asked the
			// way the press asks, `SlotIsASkillTrap`. The cost, the lock and the cooldown read above stay: the press pays,
			// is refused and starts the cooldown as the skill does, so the sweep is the player's own.
			if (Converting->SlotIsASkillTrap(Slot))
			{
				Box.bIsASkillTrap = true;
				Box.Name = SkillTrapName();
				Box.SkillTrapsStanding = ACataclysmMinion::SkillTrapsOf(Player).Num();
				const UCataclysmWeaponSlotsComponent* Held =
					Player->FindComponentByClass<UCataclysmWeaponSlotsComponent>();
				const FCataclysmWeaponSkill* Row = Held
					? Held->GetAvailableSkills().FindByPredicate(
						  [Slot](const FCataclysmWeaponSkill& Skill) { return Skill.Slot == Slot; })
					: nullptr;
				Box.bSkillTrapCastsNothing = !Row || !ACataclysmMinion::SkillGadgetMayCast(*Row);
			}
		}

		Bar.Add(Box);
	}

	return Bar;
}
