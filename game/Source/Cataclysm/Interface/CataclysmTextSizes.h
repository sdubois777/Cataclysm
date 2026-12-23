// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Containers/Map.h"
#include "Containers/StringView.h"
#include "Containers/UnrealString.h"
#include "Math/Vector2D.h"
#include "Templates/Function.h"

/**
 * THE SIZES OF THE TEXTS THE HEADS-UP DISPLAY HAS MEASURED, EACH KEPT SO THAT IT IS MEASURED ONCE. Issue #3032.
 *
 * The display is drawn anew in every frame, and to find a text's place and size it measures it, the words on a skill box
 * four times and more. Nearly all of those texts are the ones of the frame before. A text's size depends on its
 * characters, the font and the size it is drawn at, and on nothing else, so an answer never becomes wrong: the display
 * has one font, and a new screen size or Interface size asks for another size.
 */
class CATACLYSM_API FCataclysmTextSizes
{
public:
	/** The text's width and height at this size: kept from an earlier call, or `Measure`'s answer, which is then kept. */
	FVector2D SizeOf(const FString& Text, float Sized, TFunctionRef<FVector2D()> Measure);

	/** How many sizes are kept now. */
	int32 Num() const { return Kept.Num(); }

	/**
	 * The most sizes kept. When one more comes, all are dropped and the texts still on the screen are measured again:
	 * figures that change all the time, as a health bar's do, would otherwise be kept for the whole session.
	 */
	static constexpr int32 MostKept = 2048;

private:
	/** A text as it is looked for, which copies nothing. CAPITALS COUNT: a capital is wider. */
	struct FAsked
	{
		FStringView Text;
		float Sized = 0.0f;
	};

	/** A text as it is kept. */
	struct FMeasured
	{
		FString Text;
		float Sized = 0.0f;

		bool operator==(const FAsked& Asked) const
		{
			return Sized == Asked.Sized && Asked.Text.Equals(FStringView(Text), ESearchCase::CaseSensitive);
		}
		bool operator==(const FMeasured& Other) const { return *this == FAsked{Other.Text, Other.Sized}; }
		friend uint32 GetTypeHash(const FMeasured& Of) { return HashOf(Of.Text, Of.Sized); }

		/** One answer for a text as it is kept and as it is looked for. */
		static uint32 HashOf(FStringView Text, float Sized);
	};

	TMap<FMeasured, FVector2D> Kept;
};
