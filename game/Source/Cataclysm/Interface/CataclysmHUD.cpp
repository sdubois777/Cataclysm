// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmHUD.h"
#include "Cataclysm.h"
#include "Dungeon/CataclysmFloorObject.h"
#include "AbilitySystem/CataclysmAbilitySystemComponent.h"
#include "AbilitySystem/CataclysmElementVisuals.h"
#include "AbilitySystem/CataclysmFervour.h"
#include "AbilitySystem/CataclysmMadness.h"
#include "AbilitySystem/CataclysmPotions.h"
#include "AbilitySystem/CataclysmReadyAssets.h"
#include "AbilitySystem/CataclysmReaperSoul.h"
#include "Dungeon/CataclysmGraveSoulShard.h"
#include "AbilitySystem/CataclysmRemains.h"
#include "AbilitySystem/CataclysmSiphon.h"
#include "AbilitySystem/CataclysmTargeting.h"
#include "AbilitySystem/CataclysmWadeIn.h"
#include "AbilitySystem/CataclysmBelly.h"
#include "AbilitySystem/CataclysmMawPrey.h"
#include "Items/CataclysmAutoLoot.h"
#include "Items/CataclysmMawGear.h"
#include "Character/CataclysmBodyParts.h"
#include "Character/CataclysmBodySlide.h"
#include "Character/CataclysmCharacterBase.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "Character/CataclysmEnemyRarity.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmPsykerCharacter.h"
#include "Character/CataclysmVoidNexusCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmHarvestedSoul.h"
#include "Dungeon/CataclysmNexusSeal.h"
#include "BatchedElements.h"
#include "CanvasItem.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/EngineTypes.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "SceneTypes.h"
#include "Interface/CataclysmBossBar.h"
#include "Interface/CataclysmOffScreenArrow.h"
#include "Character/CataclysmHeadstoneCharacter.h"
#include "Dungeon/CataclysmSoulEmber.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Interface/CataclysmEmpireStatusBar.h"
#include "Interface/CataclysmExperienceBar.h"
#include "Interface/CataclysmFloorMap.h"
#include "Interface/CataclysmHudScale.h"
#include "Dungeon/CataclysmDungeonFloor.h"
#include "Interface/CataclysmPlayerEffects.h"
#include "Interface/CataclysmSkillBar.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmLootFilter.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ProfilingDebugging/CsvProfiler.h"

// WHAT A CSV PROFILE CAPTURE RECORDS OF THIS DISPLAY: how long each part of it took in a frame, one column a part, such
// as `CataclysmHud/GameThread/StatusLines`; and `CataclysmHud/NearTheScreen`, how many characters `FindOverheads` found.
// The frame benchmark reads them. Nothing is recorded unless a capture is running, and a build without the profiler
// compiles them out.
CSV_DEFINE_CATEGORY(CataclysmHud, true);

/** DEVELOPMENT ONLY: the box whose pop-up is drawn with no cursor over it, counted from 1, so it can be photographed. */
static TAutoConsoleVariable<int32> GCataclysmSkillPopupPictured(
	TEXT("Cataclysm.SkillPopup"), 0,
	TEXT("DEVELOPMENT ONLY. Draw the pop-up of this skill box, counted from 1 at the left; 0 follows the cursor as in play."),
	ECVF_Cheat);

namespace
{
	/**
	 * A TEXT DRAWN SEVERAL TIMES IN ONE COLOUR, EACH TIME AT ANOTHER OFFSET, IN ONE CALL: the outline of
	 * `ACataclysmHUD::DrawOutlinedText`. Issue #3032: each of the eight copies was a call of its own, and each call finds
	 * the font, its characters and its texture again. The engine's own text items draw a text's copies in one go
	 * (`FTextEffect`), but offer four at a distance of one pixel; this one hands it the offsets asked for.
	 *
	 * THE TEXT ITSELF IS NOT PART OF IT. The engine goes through a text character by character, so in one call a
	 * character's outline would cover the edge of the character before it. The copies are all of one colour, so in which
	 * order they are drawn changes nothing.
	 */
	class FCataclysmTextCopies final : public FCanvasTextStringViewItem
	{
	public:
		FCataclysmTextCopies(const FVector2D& At, const FString& InText, const UFont* InFont, const FLinearColor& Colour,
							 TConstArrayView<FVector2D> InOffsets)
			: FCanvasTextStringViewItem(At, InText, InFont, Colour), Offsets(InOffsets)
		{
			BatchedElements = nullptr; // The engine sets it when it draws the first letter, and not before.
		}

		/**
		 * Reserve room for this many corners, in all, in the buffer this text was drawn into. False when it was drawn into none,
		 * being spaces alone. ONLY AFTER IT IS DRAWN: until then there is no buffer to ask.
		 */
		bool ReserveCorners(int32 Corners)
		{
			if (!BatchedElements)
			{
				return false;
			}
			BatchedElements->ReserveVertices(Corners);
			return true;
		}

	protected:
		virtual void DrawStringInternal(FCanvas* InCanvas, const FVector2D& DrawPos, const FLinearColor& DrawColor,
										TArrayView<FTextEffect> /*TextEffects*/) override
		{
			if (Offsets.IsEmpty())
			{
				return;
			}
			// THE LAST COPY IS WHAT THE ENGINE CALLS THE TEXT, and the others are placed from it.
			const FVector2D Last = Offsets.Last();
			TArray<FTextEffect, TInlineAllocator<8>> Others;
			for (const FVector2D& Offset : Offsets.LeftChop(1))
			{
				Others.Add({FVector2f(Offset - Last), DrawColor});
			}
			FCanvasTextStringViewItem::DrawStringInternal(InCanvas, DrawPos + Last, DrawColor, Others);
		}

	private:
		TConstArrayView<FVector2D> Offsets;
	};
}

ACataclysmHUD::ACataclysmHUD()
{
	// NOTHING HERE TICKS. AHUD is driven by PostRender, which the player
	// controller calls once a frame after the scene is drawn, so a tick would
	// only be a second clock saying the same thing.
	PrimaryActorTick.bCanEverTick = false;
}

void ACataclysmHUD::DrawHUD()
{
	CSV_SCOPED_TIMING_STAT_EXCLUSIVE(CataclysmHud);
	{
		CSV_SCOPED_TIMING_STAT(CataclysmHud, EnginesOwn);
		Super::DrawHUD();
	}

	// A HEADS-UP DISPLAY WITH NO CANVAS IS NOT AN ERROR. PostRender only
	// supplies one when there is something to draw on, and the checks the
	// engine makes before then -- FApp::CanEverRender() among them -- mean this
	// method does not run at all under -nullrhi.
	if (!Canvas)
	{
		return;
	}

	// THE DISPLAY'S SCALE, ONCE A FRAME, before anything is laid out: see `HudScaleDrawn`. The heads-up display
	// scaling's second slice, 2026-12-17.
	HudScale = UCataclysmHudScale::For(static_cast<float>(Canvas->SizeX), static_cast<float>(Canvas->SizeY));

	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	DropExpired(World->GetTimeSeconds());

	// FIRST, SO EVERY BAR AND NUMBER IS DRAWN OVER IT. Issue #2805.
	DrawFloorMap();

	if (UCataclysmCombatOverlay::PlayerVitalsEnabled())
	{
		DrawPlayerVitals();
	}

	// THE BOTTOM MIDDLE, WHICH THE VITALS DO NOT USE. They stack upward from the
	// bottom LEFT, so the two do not collide -- and
	// `Cataclysm.SkillBar.TheBarDoesNotRunIntoTheHealthAndManaBars` holds that.
	if (UCataclysmSkillBar::Enabled())
	{
		DrawSkillBar();
	}

	// THE BOTTOM RIGHT, WHICH NEITHER THE VITALS NOR THE SKILL BAR USE.
	// `Cataclysm.Potions.TheBoxesDoNotRunIntoTheSkillBarOrTheVitals` holds that.
	if (UCataclysmPotions::Enabled())
	{
		DrawPotions();
	}

	// THE TOP LEFT, WHICH NOTHING ELSE ON THE DUNGEON SCREEN USES. Issue #49. It
	// shrinks to stay clear of the creature panel at its narrowest; see
	// `UCataclysmEmpireStatusBar::ScaleToFit`.
	if (UCataclysmEmpireStatusBar::Enabled())
	{
		DrawEmpireStatusBar();
	}

	const TArray<FOverhead> Overheads = FindOverheads();
	if (UCataclysmCombatOverlay::OverheadBarsEnabled())
	{
		DrawOverheadBars(Overheads);
	}

	// ONE STRETCH OF TEXTS FROM HERE TO THE DAMAGE NUMBERS, with no box between them: see `FCataclysmTextStretch`.
	LongStretch.Begin();
	if (UCataclysmCombatOverlay::RarityNamesEnabled())
	{
		DrawRarityNames(Overheads);
	}

	// UNDER THE BAR, WHICH THE RARITY NAME DOES NOT USE. Issue #1515.
	if (UCataclysmCombatOverlay::OverheadBarsEnabled())
	{
		DrawStatusLines(Overheads);
	}

	DrawDamageNumbers();
	LongStretch.End();
	DrawDropNames();
	DrawFloorObjectNames();
	{
		CSV_SCOPED_TIMING_STAT(CataclysmHud, SoulAndRemainsNames);
		DrawReaperSoulNames();
		DrawRemainsNames();
		DrawHarvestedSoulNames();
		DrawSoulShardNames();
	}

	{
		CSV_SCOPED_TIMING_STAT(CataclysmHud, Notices);
		// WHAT THE LAST DEATH COST, for a few seconds after standing back up. Issue #41, 2026-11-02.
		DrawDeathCostNotice();
		DrawSkillPoolNotice();
		DrawDoubleWarning();
		DrawTimedClock();
		DrawTheHollowsSeals();
		DrawTheSiege();

		// A RESUMED WALK WAITING FOR ITS FIRST PRESS. Issue #2970.
		DrawResumeHoldLine();
	}

	// AN ARROW AT THE SCREEN'S EDGE FOR EACH ACTIVE HEADSTONE OFF SCREEN, row 11 of the Death boss, and for each lit seal
	// off screen in the Void Nexus's room.
	if (UCataclysmOffScreenArrow::Enabled())
	{
		DrawBossFightArrows();
	}

	// AND ONE FOR THE NEAREST LIGHT WHILE VOIDLINGS CLING TO THE PLAYER. NOT BEHIND THE HEADSTONES' SWITCH, which says
	// what it is for: light is the only thing that takes them off. Step 5b of the Void plan.
	DrawLightArrow();

	// THE CATACLYSM BOSS'S BAR, AND THE CREATURE PANEL UNDER IT. Issue #3037, slice S4.
	BossBarBottomPx = -1.0f;
	if (UCataclysmBossBar::Enabled())
	{
		DrawBossBar();
	}

	// LAST, SO IT SITS ON TOP OF EVERYTHING. The panel hides most of what is
	// behind it and covers a strip of the screen; a damage number or a drop
	// name drawn after it would print over the text describing the creature.
	if (UCataclysmCreaturePanel::CreaturePanelEnabled())
	{
		DrawCreaturePanel();
	}
}

void ACataclysmHUD::DrawBossFightArrows()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, BossFightArrows);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}
	const FLinearColor Ember = UCataclysmCombatOverlay::ColourFromHex(ACataclysmSoulEmber::ColourHex);
	for (const ACataclysmHeadstoneCharacter* Stone :
		 UCataclysmOffScreenArrow::HeadstonesToPointAt(World->GetAuthGameMode<ACataclysmDungeonGameMode>()))
	{
		DrawEdgeArrowTo(Stone->GetActorLocation() + FVector(0.0, 0.0, UCataclysmOffScreenArrow::AnchorHeightCm), Ember);
	}
	const FLinearColor Lit = UCataclysmCombatOverlay::ColourFromHex(ACataclysmNexusSeal::LitColourHex);
	for (const ACataclysmNexusSeal* Seal :
		 UCataclysmOffScreenArrow::SealsToPointAt(ACataclysmDungeonGameMode::CataclysmBossIn(this)))
	{
		DrawEdgeArrowTo(Seal->GetActorLocation(), Lit);
	}
}

void ACataclysmHUD::DrawLightArrow()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, LightArrow);
	const UWorld* World = GetWorld();
	const APawn* Player = GetOwningPawn();
	if (!World || !Player)
	{
		return;
	}
	FVector Light = FVector::ZeroVector;
	if (!UCataclysmOffScreenArrow::LightToPointAt(World->GetAuthGameMode<ACataclysmDungeonGameMode>(),
												  Player->GetActorLocation(), Light))
	{
		return;
	}
	// IN THE COLOUR THE LIGHT ITSELF IS DRAWN IN, Celestial's, so the arrow and what it points at look alike.
	FLinearColor Fill = FLinearColor::White;
	FLinearColor Second = Fill;
	UCataclysmElementVisuals::ColoursFor(FName(TEXT("Celestial")), Fill, Second);
	DrawEdgeArrowTo(Light, Fill);
}

void ACataclysmHUD::DrawEdgeArrowTo(const FVector& Where, const FLinearColor& Fill)
{
	if (!Canvas)
	{
		return;
	}
	const FCataclysmEdgeArrow Arrow = UCataclysmOffScreenArrow::ArrowFor(
		Project(Where, /*bClampToZeroPlane=*/false), FVector2D(Canvas->SizeX, Canvas->SizeY), HudScale);
	if (!Arrow.bShown)
	{
		return;
	}
	FVector2D Point;
	FVector2D Left;
	FVector2D Right;
	UCataclysmOffScreenArrow::CornersOf(Arrow, Point, Left, Right, HudScale);

	// FILLED WITH LINES FROM ITS POINT TO ITS BASE: the HUD draws no triangle without a new module dependency (the
	// engine's triangle item needs RenderCore's white texture), and lines are what it already draws. Then its outline.
	constexpr int32 Strokes = 12;
	for (int32 Stroke = 0; Stroke <= Strokes; ++Stroke)
	{
		const FVector2D To = FMath::Lerp(Left, Right, static_cast<double>(Stroke) / Strokes);
		DrawLine(Point.X, Point.Y, To.X, To.Y, Fill, Px(2.0f));
	}
	const FLinearColor Edge = UCataclysmCombatOverlay::ColourFromHex(UCataclysmCombatOverlay::BarBackingHex);
	DrawLine(Point.X, Point.Y, Left.X, Left.Y, Edge, Px(1.0f));
	DrawLine(Left.X, Left.Y, Right.X, Right.Y, Edge, Px(1.0f));
	DrawLine(Right.X, Right.Y, Point.X, Point.Y, Edge, Px(1.0f));
}

void ACataclysmHUD::AddDamageNumber(const FCataclysmDamageNumber& Number)
{
	Numbers.Add(Number);

	// THE OLDEST GO FIRST. They are the ones already fading, so the ceiling
	// costs the numbers a player has largely finished reading rather than the
	// one describing the blow that just landed.
	const int32 Excess =
		Numbers.Num() - UCataclysmCombatOverlay::MaxNumbersWaiting;
	if (Excess > 0)
	{
		Numbers.RemoveAt(0, Excess, EAllowShrinking::No);
	}
}

void ACataclysmHUD::DropExpired(float WorldSeconds)
{
	Numbers.RemoveAll([WorldSeconds](const FCataclysmDamageNumber& Number)
	{
		return WorldSeconds - Number.StartedAt
			>= UCataclysmCombatOverlay::NumberLifetimeSeconds;
	});
}

UFont* ACataclysmHUD::OverlayFont() const
{
	// THE ENGINE'S OWN FONT, WHICH IS WHY THIS FEATURE SHIPS NO ASSET. There is
	// no font anywhere under game/Content and none is needed: AHUD::DrawText
	// falls back to the engine's font when handed null, and one is asked for
	// explicitly only so GetTextSize measures the same font that DrawText will
	// draw with. A mismatch there would centre text against the wrong width.
	//
	// THE LARGE ONE RATHER THAN THE MEDIUM ONE, SINCE ISSUE #671. The project
	// owner played a build where every number was drawn at 1.6 times the medium
	// font and reported it as "pretty small". Scaling a fixed-size font further
	// eventually blurs it rather than enlarging it, so the larger face carries
	// part of the increase and the scale carries the rest.
	return GEngine ? GEngine->GetLargeFont() : nullptr;
}

void ACataclysmHUD::DrawBar(float ScreenX, float ScreenY, float Width,
							float Height, float Fraction,
							const FLinearColor& Fill, float Opacity)
{
	FLinearColor Backing =
		UCataclysmCombatOverlay::ColourFromHex(
			UCataclysmCombatOverlay::BarBackingHex);
	Backing.A = Opacity;

	// THE DARK BACKING IS DRAWN WIDER THAN THE FILL ON EVERY SIDE, so it reads
	// as an outline. It is the same trick the attack telegraph uses with its
	// outermost near-black ring, and for the same reason: the design guarantees
	// a world surface stays under 30% brightness, which holds a large fill
	// against a floor but says nothing about a seven pixel bar seen against
	// Demonic lava or a Celestial wall. With the backing, the contrast is a
	// property of the bar rather than of wherever it is standing.
	DrawRect(Backing, ScreenX - Px(BarBackingInsetPx), ScreenY - Px(BarBackingInsetPx),
			 Width + Px(BarBackingInsetPx) * 2.0f,
			 Height + Px(BarBackingInsetPx) * 2.0f);

	const float Filled = Width * FMath::Clamp(Fraction, 0.0f, 1.0f);
	if (Filled <= 0.0f)
	{
		return;
	}

	FLinearColor Drawn = Fill;
	Drawn.A = Opacity;
	DrawRect(Drawn, ScreenX, ScreenY, Filled, Height);
}

FBox2D ACataclysmHUD::MeasureTextCentred(const FString& Text, float CentreX,
										float TopY, float Scale)
{
	UFont* Font = OverlayFont();

	// THE BASE SIZE IS APPLIED AT THIS ONE POINT rather than at each caller. It
	// covers the floating damage numbers and the player's own health and mana
	// figures together, and the project owner's complaint after playing was that
	// the font is "too small in general" rather than about either one. Issue
	// #668.
	//
	// THE CALLER'S Scale STAYS RELATIVE. UCataclysmCombatOverlay::ScaleFor
	// answers 1.0 for an ordinary blow, 0.7 for a damage over time tick and 1.35
	// for a critical strike, and those are ratios between numbers rather than
	// absolute sizes. Multiplying here keeps that separation: the overlay decides
	// what is bigger than what, and the heads-up display decides how big.
	//
	// MEASURING AND DRAWING BOTH DO THIS MULTIPLICATION, and they have to agree,
	// which is why DrawOutlinedText takes the same Scale rather than a size in
	// pixels.
	//
	// AND THE DISPLAY'S SCALE HERE TOO, `HudScaleDrawn`, so every caller's size stays its size at 1080 and 100%.
	const float Sized = Scale * TextScale * HudScale;

	// MEASURED ONCE AND KEPT, since issue #3032: see `FCataclysmTextSizes`. NOT WITHOUT A CANVAS, which measures
	// nothing: that answer must not be kept.
	const FVector2D Size = !Canvas ? FVector2D::ZeroVector : TextSizes.SizeOf(Text, Sized, [this, &Text, Font, Sized]()
	{
		float Wide = 0.0f;
		float High = 0.0f;
		GetTextSize(Text, Wide, High, Font, Sized);
		return FVector2D(Wide, High);
	});
	const float Width = static_cast<float>(Size.X);
	const float Height = static_cast<float>(Size.Y);

	const float Left = CentreX - Width * 0.5f;

	// THE RECTANGLE THE TEXT ITSELF FILLS, not the outline around it. The
	// outline is one pixel of spread and including it would make two names
	// drawn close together overlap slightly more than they look like they do.
	return FBox2D(FVector2D(Left, TopY), FVector2D(Left + Width, TopY + Height));
}

void ACataclysmHUD::DrawPlaced(const FCataclysmPlacedText& Placed, const FLinearColor& Colour)
{
	// A PLACED SIZE ALREADY CARRIES THE DISPLAY'S SCALE, since it was measured with `MeasureAtSize` at a
	// size times the scale, so it is divided back out before `DrawOutlinedText` multiplies it in.
	if (Placed.IsShown() && HudScale > 0.0f)
	{
		DrawOutlinedText(Placed.Text, Colour, static_cast<float>(Placed.TopLeft.X), static_cast<float>(Placed.TopLeft.Y),
						 Placed.Scale / HudScale);
	}
}

FVector2D ACataclysmHUD::MeasureAtSize(const FString& Text, float Sized)
{
	return HudScale > 0.0f ? FVector2D(MeasureTextCentred(Text, 0.0f, 0.0f, Sized / HudScale).GetSize())
						   : FVector2D::ZeroVector;
}

float ACataclysmHUD::OutlineSpreadFor(float Sized)
{
	return FMath::Max(1.0f, FMath::RoundToFloat(Sized));
}

float ACataclysmHUD::OverheadNameTop(float AnchorY, float LineHeight, float Scale)
{
	return AnchorY - LineHeight - UCataclysmCombatOverlay::RarityNameGapPx * Scale - BarBackingInsetPx * Scale;
}

float ACataclysmHUD::OverheadStatusTop(float AnchorY, float Scale)
{
	return AnchorY + OverheadBarHeightPx * Scale + BarBackingInsetPx * Scale
		+ UCataclysmCombatOverlay::RarityNameGapPx * Scale;
}

float ACataclysmHUD::OverheadReach(float LineHeight, float Scale)
{
	// THE STATUS LINE'S LOWER EDGE IS THE FURTHEST: the name starts from the anchor and not from under the bar.
	return OverheadStatusTop(0.0f, Scale) + LineHeight
		+ OutlineSpreadFor(UCataclysmCombatOverlay::RarityNameScale * TextScale * Scale);
}

TArray<FCataclysmPlacedText> ACataclysmHUD::PoolTextOnBar(const FString& Figures, const FString& Reserved,
														  const FBox2D& Bar, float BandShare, float ScaleMost,
														  FCataclysmMeasureText Measure)
{
	// INSIDE THE BAR BY THE OUTLINE'S SPREAD AT THE LARGEST SIZE, which no smaller size spreads further than.
	const double Inset = OutlineSpreadFor(ScaleMost * TextScale);
	const auto Place = [&Measure, ScaleMost, Inset](const FString& Text, const FBox2D& Part)
	{
		const FBox2D Room(Part.Min + FVector2D(Inset, Inset), Part.Max - FVector2D(Inset, Inset));
		if (Text.IsEmpty() || Room.Max.X <= Room.Min.X || Room.Max.Y <= Room.Min.Y)
		{
			FCataclysmPlacedText Nothing;
			Nothing.Text = Text;
			return Nothing; // A scale of 0: never wide enough to keep apart.
		}
		return UCataclysmSkillBar::PlaceIn(Text, Text, ScaleMost, Room, ECataclysmTextAlign::Centre, Measure);
	};

	TArray<FCataclysmPlacedText> Placed;
	const float Band = FMath::Clamp(BandShare, 0.0f, 1.0f);
	if (Reserved.IsEmpty() || Band <= 0.0f)
	{
		Placed.Add(Place(Figures, Bar));
		return Placed;
	}

	const double Split = Bar.Min.X + (Bar.Max.X - Bar.Min.X) * (1.0 - Band);
	const FCataclysmPlacedText Filled = Place(Figures, FBox2D(Bar.Min, FVector2D(Split, Bar.Max.Y)));
	const FCataclysmPlacedText Banded = Place(Reserved, FBox2D(FVector2D(Split, Bar.Min.Y), Bar.Max));
	// THE SIZE THE WORDS GET ACROSS THE WHOLE BAR is what a part is compared with: the bar's height holds them well
	// below `ScaleMost`, so a part is not short of room merely for being below that.
	const float Least = Place(Figures.IsEmpty() ? Reserved : Figures, Bar).Scale * PoolTextSplitLeast;
	if ((Figures.IsEmpty() || Filled.Scale >= Least) && Banded.Scale >= Least)
	{
		Placed.Add(Filled);
		Placed.Add(Banded);
		return Placed;
	}

	const FString Joined = Figures.IsEmpty() ? Reserved : Figures + TEXT(", ") + Reserved;
	Placed.Add(Place(Joined, Bar));
	return Placed;
}

void ACataclysmHUD::DrawPoolText(const FString& Figures, const FString& Reserved, const FBox2D& Bar, float BandShare)
{
	const auto Measure = [this](const FString& Text, float Sized) { return MeasureAtSize(Text, Sized); };
	PoolBarLast = Bar;
	PoolTextLast = PoolTextOnBar(Figures, Reserved, Bar, BandShare, PoolTextScaleMost * HudScale, Measure);
	for (const FCataclysmPlacedText& Piece : PoolTextLast)
	{
		DrawPlaced(Piece, FLinearColor::White);
	}
}

FBox2D ACataclysmHUD::DrawTextCentred(const FString& Text,
									  const FLinearColor& Colour, float CentreX,
									  float TopY, float Scale)
{
	const FBox2D Where = MeasureTextCentred(Text, CentreX, TopY, Scale);
	DrawOutlinedText(Text, Colour, Where.Min.X, Where.Min.Y, Scale);
	return Where;
}

void ACataclysmHUD::DrawOutlinedText(const FString& Text,
									 const FLinearColor& Colour, float Left,
									 float Top, float Scale)
{
	if (!Canvas || Text.IsEmpty())
	{
		return;
	}
	const UFont* Font = OverlayFont();
	const float Sized = Scale * TextScale * HudScale; // As `MeasureTextCentred` sizes it.

	// A BLACK OUTLINE, BECAUSE A COLOUR ALONE DOES NOT SURVIVE THE FLOOR IT IS
	// STANDING ON. The project owner played a build without one and reported the
	// numbers washing out against pale stone; the critical strike colour is amber
	// orange and the ordinary one a warm near-white, and both are light. Issue
	// #671.
	//
	// THE SAME ANSWER THE BARS ALREADY USE, and for the reason DrawBar states:
	// the design guarantees a world surface stays under 30% brightness, which is
	// enough for a large fill and says nothing about a few pixels of text seen
	// against Demonic lava or a Celestial wall. With an outline, the contrast is
	// a property of the text rather than of wherever it is drawn.
	//
	// EIGHT OFFSETS RATHER THAN FOUR. Four leaves the diagonals thin, and it
	// shows at this size. The eight go to the engine in one call, since issue
	// #3032: see `FCataclysmTextCopies`.
	const float Spread = OutlineSpreadFor(Sized);
	const FVector2D Offsets[] = {
		{ -Spread, -Spread }, { 0.0f, -Spread }, { Spread, -Spread },
		{ -Spread,    0.0f },                    { Spread,    0.0f },
		{ -Spread,  Spread }, { 0.0f,  Spread }, { Spread,  Spread },
	};

	FLinearColor Outline = FLinearColor::Black;
	Outline.A = Colour.A;

	const FVector2D At(Left, Top);
	FCataclysmTextCopies Around(At, Text, Font, Outline, Offsets);
	Around.Scale = FVector2D(Sized, Sized);
	Canvas->DrawItem(Around);

	// THE ROOM FOR THE REST OF THE LONG STRETCH, once its first text has given it a buffer.
	LongStretch.Count(Text);
	const int32 Corners = LongStretch.CornersToReserve();
	if (Corners > 0 && Around.ReserveCorners(Corners))
	{
		LongStretch.Reserved();
	}

	FCanvasTextStringViewItem Words(At, Text, Font, Colour);
	Words.Scale = FVector2D(Sized, Sized);
	Canvas->DrawItem(Words);
}

void ACataclysmHUD::DrawEmpireStatusBar()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, EmpireStatusBar);
	// THE FIGURES EVERY FRAME, AND THEY ARE A FEW INTEGERS: the run's dungeon count, its day, the days owed and one
	// pass over its dungeons into a set held inline.
	const FCataclysmEmpireStatusFacts Facts = UCataclysmEmpireStatusBar::FactsForWorld(this);

	// NOTHING WHILE NO RUN IS BOUND, ruling (c) of 2026-11-02.
	if (!Facts.bRunBound)
	{
		return;
	}

	// THE LINE ONLY WHEN A FIGURE HAS CHANGED. Writing it is four formatted strings and measuring it asks the font for
	// every glyph, and the figures change a few times a day of play rather than sixty times a second. Measured at its
	// own size, so it can be shrunk to the room beside the creature panel below.
	if (EmpireStatusLine.IsEmpty() || !Facts.HasTheSameFiguresAs(EmpireStatusFactsDrawn)
		|| EmpireStatusMeasuredAtHudScale != HudScale)
	{
		EmpireStatusLine = UCataclysmEmpireStatusBar::LineFor(Facts);
		EmpireStatusFactsDrawn = Facts;
		EmpireStatusMeasuredAtHudScale = HudScale;

		const FBox2D AtBase = MeasureTextCentred(EmpireStatusLine, 0.0f, 0.0f, UCataclysmEmpireStatusBar::BaseScale);
		EmpireStatusWidthAtBase = static_cast<float>(AtBase.Max.X - AtBase.Min.X);
	}

	// THE SCALE EVERY FRAME, since the window can be resized under a line that has not changed.
	const float Scale =
		UCataclysmEmpireStatusBar::ScaleToFit(EmpireStatusWidthAtBase, static_cast<float>(Canvas->SizeX), HudScale);

	DrawOutlinedText(EmpireStatusLine, UCataclysmCombatOverlay::ColourFromHex(UCataclysmEmpireStatusBar::TextHex),
					 Px(UCataclysmEmpireStatusBar::LeftPx), Px(UCataclysmEmpireStatusBar::TopPx), Scale);
}

void ACataclysmHUD::DrawPlayerPool(float Top, float Current, float Maximum,
								   const TCHAR* FillHex, float Reserved,
								   const TCHAR* ReservedHex, bool bLabelReserved,
								   float Counted)
{
	const float Left = Px(PlayerBarMarginPx);

	DrawBar(Left, Top, Px(PlayerBarWidthPx), Px(PlayerBarHeightPx),
			UCataclysmCombatOverlay::BarFractionFor(Current, Maximum),
			UCataclysmCombatOverlay::ColourFromHex(FillHex), 1.0f);

	// THE PART THAT IS OWED, WHILE IT COUNTS AS MISSING (Deficit): the end of the fill, down to the health the
	// character counts as having.
	if (Counted >= 0.0f && Counted < Current)
	{
		const float From = UCataclysmCombatOverlay::BarFractionFor(Counted, Maximum);
		const float To = UCataclysmCombatOverlay::BarFractionFor(Current, Maximum);
		DrawBar(Left + Px(PlayerBarWidthPx) * From, Top,
				Px(PlayerBarWidthPx) * (To - From), Px(PlayerBarHeightPx), 1.0f,
				UCataclysmCombatOverlay::ColourFromHex(UCataclysmCombatOverlay::HealthOwedHex), 1.0f);
	}

	// THE RESERVED PART, AT THE END THE FILL CAN NEVER REACH. Issue #1833. Its
	// share of the bar is the same fraction the fill uses, so a character with
	// 80% reserved sees the last four fifths of its bar dark, and the fill
	// stops where the band begins. Before the figures, which stay readable.
	const float Band = UCataclysmCombatOverlay::BarFractionFor(Reserved, Maximum);
	if (Band > 0.0f)
	{
		DrawBar(Left + Px(PlayerBarWidthPx) * (1.0f - Band), Top,
				Px(PlayerBarWidthPx) * Band, Px(PlayerBarHeightPx), 1.0f,
				UCataclysmCombatOverlay::ColourFromHex(
					ReservedHex ? ReservedHex
								: UCataclysmCombatOverlay::HealthReservedHex), 1.0f);

	}

	// THE FIGURE, ON THE FERVOUR BAR ONLY. Ruled 2026-09-30: a Fervour
	// reserve decides whether the next summon is allowed, so the player
	// needs the number in a fight; a health reserve is on the sheet. Drawn
	// with the figures below, in the band.
	const FString ReservedLabel =
		Band > 0.0f && bLabelReserved ? UCataclysmCombatOverlay::ReservedTextFor(Reserved) : FString();

	// THE FIGURES AS WELL AS THE BAR, because the whole reason this exists is to
	// judge combat numbers. A bar answers "how close am I to dying" and the
	// figures answer "did that hit do what the design says". Issue #518 was
	// about the second one, and issue #653 showed the first is not enough on its
	// own either: a mana pool at zero and a mana pool at one look the same on a
	// bar that short, and the difference decides whether anything can be cast.
	//
	// AND THE FIGURES ARE NOT PRINTED HERE. UCataclysmCombatOverlay::PoolTextFor
	// is what builds them, because a pool with anything left in it must never
	// read zero and rounding alone breaks that. Issue #743: this printed
	// "0 / 500" for a character alive on a fraction of a point, which is the
	// one thing a health readout must not say about somebody still standing.
	//
	// EACH INSIDE THE BAR, the figures in the part the fill reaches and the label in the band: `PoolTextOnBar`.
	// HEALTH THAT COUNTS AS LESS THAN IT IS SAYS SO AFTER ITS FIGURES (Deficit), and Fervour that counts as more (Low Life).
	DrawPoolText(UCataclysmCombatOverlay::PoolTextFor(Current, Maximum)
					 + UCataclysmCombatOverlay::CountsAsTextFor(Current, Counted), ReservedLabel,
				 FBox2D(FVector2D(Left, Top), FVector2D(Left + Px(PlayerBarWidthPx), Top + Px(PlayerBarHeightPx))), Band);
}

void ACataclysmHUD::DrawSkillPoolNotice()
{
	// NOTHING HERE DECIDES ANYTHING: whether the notice is up and what it says is the pawn's
	// (`SkillPoolNoticeIsUpAt`, `SkillPoolNoticeAt`). Issue #837 slice 2.
	const ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(GetOwningPawn());
	const UWorld* World = GetWorld();
	if (Player == nullptr || World == nullptr || Canvas == nullptr)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (!Player->SkillPoolNoticeIsUpAt(Now))
	{
		return;
	}
	const FString Notice = Player->SkillPoolNoticeAt(Now);
	const float Widest = static_cast<float>(MeasureTextCentred(Notice, 0.0f, 0.0f, SkillPoolNoticeScale).GetSize().X);
	const float Room = static_cast<float>(Canvas->SizeX) * SkillPoolNoticeWidthShare;
	const float Scale = (Widest > Room && Widest > 0.0f) ? SkillPoolNoticeScale * Room / Widest : SkillPoolNoticeScale;
	DrawTextCentred(Notice, FLinearColor::White, Canvas->SizeX * 0.5f, Canvas->SizeY * SkillPoolNoticeTopShare, Scale);
}

void ACataclysmHUD::DrawDoubleWarning()
{
	// NOTHING HERE DECIDES ANYTHING: when it is said is the dungeon game mode's, its words are `FCataclysmDoubleWarning`'s
	// and whether it is still up is the pawn's. Issue #2693. Drawn as `DrawSkillPoolNotice` draws its own.
	const ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(GetOwningPawn());
	const UWorld* World = GetWorld();
	if (Player == nullptr || World == nullptr || Canvas == nullptr)
	{
		return;
	}
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (!Player->DoubleWarningIsUpAt(Now))
	{
		return;
	}
	const FString Warning = Player->DoubleWarningAt(Now);
	const float Widest = static_cast<float>(MeasureTextCentred(Warning, 0.0f, 0.0f, DoubleWarningScale).GetSize().X);
	const float Room = static_cast<float>(Canvas->SizeX) * DoubleWarningWidthShare;
	const float Scale = (Widest > Room && Widest > 0.0f) ? DoubleWarningScale * Room / Widest : DoubleWarningScale;
	DrawTextCentred(Warning, FLinearColor::White, Canvas->SizeX * 0.5f, Canvas->SizeY * DoubleWarningTopShare, Scale);
}

void ACataclysmHUD::DrawTimedClock()
{
	const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	if (Mode == nullptr || Canvas == nullptr || !Mode->ClockOfTheWalk().IsRunning())
	{
		return;
	}
	const float Left = Mode->ClockOfTheWalk().SecondsLeft();
	const FBox2D Clock = DrawTextCentred(FCataclysmTimedClock::Shown(Left),
										 Left <= FCataclysmTimedClock::SecondsThatWarn ? FLinearColor::Red
																					   : FLinearColor::White,
										 Canvas->SizeX * 0.5f, Canvas->SizeY * TimedClockTopShare, TimedClockScale);
	const int32 Items = FCataclysmTimedClock::LastBossItems(Mode->FloorsDown(Mode->ChooseTotalFloors())) + Mode->ItemsMoreForTheTimeLeft();
	DrawTextCentred(FCataclysmTimedClock::LootLine(Items), FLinearColor::White, Canvas->SizeX * 0.5f, Clock.Max.Y,
					TimedLootLineScale);
}

void ACataclysmHUD::DrawTheHollowsSeals()
{
	const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	const FString Goal = Mode ? Mode->HollowGoalLine() : FString();
	if (Canvas == nullptr || Goal.IsEmpty())
	{
		return;
	}
	// WHERE A TIMED DUNGEON'S CLOCK IS: a Hollow has none. How many seals are shut, under it a thin bar while one is neither
	// open nor shut, and under that what to do.
	const float Middle = Canvas->SizeX * 0.5f;
	float Top = static_cast<float>(DrawTextCentred(Goal, FLinearColor::White, Middle, Canvas->SizeY * TimedClockTopShare,
												   TimedLootLineScale).Max.Y);
	if (const FCataclysmHollowSeal* Seal = Mode->HollowSealOnTheBar())
	{
		const float Width = Canvas->SizeX * 0.12f;
		const float Height = FMath::Max(3.0f, Canvas->SizeY * 0.006f);
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), Middle - Width * 0.5f, Top + Height, Width, Height);
		DrawRect(FLinearColor(FColor::FromHex(ACataclysmHollowSeal::ShutHex)), Middle - Width * 0.5f, Top + Height,
				 Width * Seal->Progress(), Height);
		// A MARK WHERE EACH WAVE BUT THE LAST COMES, dark once it has come. The last comes as the bar is full.
		for (int32 Wave = 1; Wave < FCataclysmHollowSeal::WavesASeal; ++Wave)
		{
			const float At = Middle - Width * 0.5f + Width * Wave / FCataclysmHollowSeal::WavesASeal;
			DrawRect(Wave <= Seal->WavesCome() ? FLinearColor(0.02f, 0.01f, 0.04f, 0.9f) : FLinearColor::White, At - 1.0f,
					 Top + Height * 0.5f, 2.0f, Height * 2.0f);
		}
		Top += Height * 3.5f;
	}
	const FString Help = Mode->HollowHelpLine();
	if (!Help.IsEmpty())
	{
		DrawTextCentred(Help, FLinearColor::White, Middle, Top, TimedLootLineScale);
	}
}

void ACataclysmHUD::DrawTheSiege()
{
	const ACataclysmDungeonGameMode* Mode = ACataclysmDungeonGameMode::InWorld(GetWorld());
	const FString Goal = Mode ? Mode->SiegeGoalLine() : FString();
	if (Canvas == nullptr || Goal.IsEmpty())
	{
		return;
	}
	// WHERE A HOLLOW SAYS WHAT IT ASKS FOR: no dungeon is both.
	const float Middle = Canvas->SizeX * 0.5f;
	float Top = static_cast<float>(DrawTextCentred(Goal, FLinearColor::White, Middle, Canvas->SizeY * TimedClockTopShare,
												   TimedLootLineScale).Max.Y);
	if (const float Share = Mode->SiegeBarShare(); Share >= 0.0f)
	{
		const float Width = Canvas->SizeX * 0.12f;
		const float Height = FMath::Max(3.0f, Canvas->SizeY * 0.006f);
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), Middle - Width * 0.5f, Top + Height, Width, Height);
		DrawRect(FLinearColor(0.42f, 0.045f, 0.03f), Middle - Width * 0.5f, Top + Height, Width * FMath::Min(Share, 1.0f), Height);
		Top += Height * 3.5f;
	}
	const FString Help = Mode->SiegeHelpLine();
	if (!Help.IsEmpty())
	{
		DrawTextCentred(Help, FLinearColor::White, Middle, Top, TimedLootLineScale);
	}
}

void ACataclysmHUD::DrawDeathCostNotice()
{
	// NOTHING HERE DECIDES ANYTHING, for the reason this class's header gives. Whether the notice is up and what it
	// says is `ACataclysmPlayerCharacter::DeathCostNoticeIsUpAt` and `DeathCostNoticeAt`, whose words are
	// `UCataclysmEmpireMapLayout::LastDeathLine`; this lays them out and draws them.
	const ACataclysmPlayerCharacter* Player = Cast<ACataclysmPlayerCharacter>(GetOwningPawn());
	const UWorld* World = GetWorld();
	if (Player == nullptr || World == nullptr || Canvas == nullptr)
	{
		return;
	}

	// WHETHER IT IS UP EVERY FRAME, AND THAT IS TWO FLOATS COMPARED: no string is copied while it is down, which is
	// nearly always.
	const float Now = static_cast<float>(World->GetTimeSeconds());
	if (!Player->DeathCostNoticeIsUpAt(Now))
	{
		return;
	}

	// THE LINES ONLY WHEN THE POSTING HAS CHANGED, the form `DrawEmpireStatusBar` keeps its line in (issue #49).
	// Copying the notice, splitting it and measuring it asks the font for every glyph, and a notice is posted once a
	// death rather than sixty times a second.
	//
	// TWO LINES, BROKEN AFTER THE FIRST SENTENCE: where and when the player died, then what it cost. As one line it
	// is wider than most screens at this display's text size.
	const float PostedAt = Player->DeathCostNoticePostedAtSeconds();
	if (DeathCostNoticeLines.IsEmpty() || PostedAt != DeathCostNoticeLinesPostedAt
		|| DeathCostNoticeMeasuredAtHudScale != HudScale)
	{
		DeathCostNoticeMeasuredAtHudScale = HudScale;
		const FString Notice = Player->DeathCostNoticeAt(Now);
		DeathCostNoticeLines.Reset();
		FString Head;
		FString Tail;
		if (Notice.Split(TEXT(". "), &Head, &Tail, ESearchCase::CaseSensitive))
		{
			DeathCostNoticeLines.Add(Head + TEXT("."));
			DeathCostNoticeLines.Add(Tail);
		}
		else
		{
			DeathCostNoticeLines.Add(Notice);
		}
		DeathCostNoticeLinesPostedAt = PostedAt;

		DeathCostNoticeWidestAtScale = 0.0f;
		for (const FString& Line : DeathCostNoticeLines)
		{
			const FBox2D Measured = MeasureTextCentred(Line, 0.0f, 0.0f, DeathCostNoticeScale);
			DeathCostNoticeWidestAtScale =
				FMath::Max(DeathCostNoticeWidestAtScale, static_cast<float>(Measured.GetSize().X));
		}
	}

	// AND SHRUNK TO FIT when the wider line would still run past the screen's edges: a long list of fallen cities
	// can. EVERY FRAME, since the window can be resized under a notice that has not changed.
	const float Widest = DeathCostNoticeWidestAtScale;
	const float Room = static_cast<float>(Canvas->SizeX) * DeathCostNoticeWidthShare;
	const float FittedScale = (Widest > Room && Widest > 0.0f)
		? DeathCostNoticeScale * Room / Widest
		: DeathCostNoticeScale;

	// IN THE NOTICE INK THE SKILL BAR'S OWN NOTICE USES, centred, a little above the middle of the screen, which is
	// clear of the bars at the bottom and of the creature panel at the top.
	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::LockedNoticeInkHex);
	float Top = static_cast<float>(Canvas->SizeY) * DeathCostNoticeTopShare;
	for (const FString& Line : DeathCostNoticeLines)
	{
		const FBox2D Drawn = DrawTextCentred(Line, Ink, static_cast<float>(Canvas->SizeX) * 0.5f, Top, FittedScale);
		Top = static_cast<float>(Drawn.Max.Y) + Px(DeathCostNoticeLineGapPx);
	}
}

void ACataclysmHUD::DrawResumeHoldLine()
{
	ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayerController());
	if (Controller == nullptr || Canvas == nullptr || !Controller->IsHeldUntilFirstInput())
	{
		return;
	}
	Controller->LogTheHeldViewOnce(); // The first frame drawn during the hold, once: what the screen shows.

	// IN THE NOTICE INK THE DEATH COST AND THE SKILL BAR'S NOTICES USE, centred.
	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::LockedNoticeInkHex);
	DrawTextCentred(ACataclysmPlayerController::HeldUntilFirstInputLine(), Ink, static_cast<float>(Canvas->SizeX) * 0.5f,
					static_cast<float>(Canvas->SizeY) * ResumeHoldLineTopShare, ResumeHoldLineScale);
}

void ACataclysmHUD::DrawPotions()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, Potions);
	const APawn* Pawn = GetOwningPawn();
	if (!Pawn || !Canvas)
	{
		return;
	}

	const FLinearColor Edge =
		UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::BoxEdgeHex);
	const FLinearColor Backing =
		UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::ReadyHex);
	const FLinearColor Fill =
		UCataclysmCombatOverlay::ColourFromHex(UCataclysmCombatOverlay::HealthFillHex);
	const FLinearColor Dimmed =
		UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::CoolingHex);
	const bool bForbidden = UCataclysmPotions::AreForbiddenFor(Pawn);
	const auto Measure = [this](const FString& Text, float Sized) { return MeasureAtSize(Text, Sized); };
	// THE ROW'S OWN SCALE: the display's, unless at it the row would meet the skill bar and its "K: skills", which a
	// narrow screen at a large Interface size reaches. See `UCataclysmSkillBar::PotionScaleFor`.
	// THE BAR HAS A BOX FOR EVERY SLOT IT SHOWS, whatever is in it, so the boxes are counted without reading the skills.
	const int32 BarBoxes = UCataclysmSkillBar::Enabled() ? UCataclysmSkillBar::SlotsShown().Num() : 0;
	const float RowScale = UCataclysmSkillBar::PotionScaleFor(BarBoxes, Canvas->SizeX, Canvas->SizeY, Measure, HudScale);
	const float Size = UCataclysmPotions::BoxSizePx * RowScale;
	const float Inset = BarBackingInsetPx * RowScale;

	for (int32 Slot = 0; Slot < UCataclysmPotions::SlotCount; ++Slot)
	{
		const float Charges = UCataclysmPotions::ChargesIn(Pawn, Slot);
		const FVector2D At =
			UCataclysmPotions::BoxOriginFor(Slot, Canvas->SizeX, Canvas->SizeY, RowScale);

		DrawRect(Edge, At.X - Inset, At.Y - Inset,
				 Size + Inset * 2.0f, Size + Inset * 2.0f);
		DrawRect(Backing, At.X, At.Y, Size, Size);

		// THE CHARGES, FILLED FROM THE BOTTOM, the way a flask is drawn.
		const float Filled = Size * UCataclysmPotions::FillFractionFor(Charges);
		DrawRect(Fill, At.X, At.Y + Size - Filled, Size, Filled);

		const int32 Drinks = UCataclysmPotions::DrinksIn(Charges);
		if (Drinks == 0 || bForbidden)
		{
			DrawRect(Dimmed, At.X, At.Y, Size, Size);
		}

		// CROSSED OUT WHERE THE FLOOR FORBIDS POTIONS, the Famine modifier Hard
		// Mode, so a refused key is explained before it is pressed.
		if (bForbidden)
		{
			DrawLine(At.X, At.Y, At.X + Size, At.Y + Size, FLinearColor::Red, 2.0f * RowScale);
			DrawLine(At.X + Size, At.Y, At.X, At.Y + Size, FLinearColor::Red, 2.0f * RowScale);
		}

		// The key is the slot's number plus one: slot 0 is on the 2 key. Each in a measured place of its own: see
		// `UCataclysmSkillBar::PotionTextFor`.
		const FCataclysmPotionBoxText Text = UCataclysmSkillBar::PotionTextFor(
			FString::FromInt(Slot + 2), FString::FromInt(Drinks), At, Size, Measure, RowScale);
		DrawPlaced(Text.Key, FLinearColor::White);
		DrawPlaced(Text.Drinks, FLinearColor::White);
	}
}

bool ACataclysmHUD::IsTheFloorMapDrawn() const
{
	const ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayerController());
	const APawn* Body = Controller ? Controller->GetPawn() : nullptr;
	const ACataclysmDungeonGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
	const ACataclysmDungeonFloor* Floor = Mode ? Mode->CurrentFloor.Get() : nullptr;
	const bool bHasFloor = Body && Floor && Floor->IsBuilt();
	return Controller
		&& UCataclysmFloorMap::ShouldDraw(Controller->IsFloorMapShown(), bHasFloor, Controller->IsAFullScreenOpen());
}

void ACataclysmHUD::DrawFloorMap()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, FloorMap);
	using Map = UCataclysmFloorMap;

	if (!IsTheFloorMapDrawn())
	{
		return;
	}
	// IsTheFloorMapDrawn has found each of these; they are looked up again here to be used.
	const ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayerController());
	const APawn* Body = Controller ? Controller->GetPawn() : nullptr;
	const ACataclysmDungeonGameMode* Mode = GetWorld() ? GetWorld()->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr;
	ACataclysmDungeonFloor* Floor = Mode ? Mode->CurrentFloor.Get() : nullptr;
	if (!Body || !Floor)
	{
		return;
	}

	const FCataclysmFloorPlan& Plan = Floor->GetPlan();
	if (Floor != FloorMapRunsFloor.Get() || Floor->SeenChangeCount() != FloorMapRunsChange)
	{
		FloorMapRuns = Map::RunsOf(Plan, Floor->SeenCells());
		FloorMapHouseRuns = Map::HouseRunsOf(Plan, Floor->SeenCells());
		FloorMapRunsFloor = Floor;
		FloorMapRunsChange = Floor->SeenChangeCount();
	}

	const FCataclysmFloorMapLayout Layout = Map::LayoutFor(FVector2D(Canvas->SizeX, Canvas->SizeY));
	const FVector2D PlayerCell = Floor->CellPositionOfWorld(Body->GetActorLocation());
	const float Scale = Layout.Scale; // The display's scale, `HudScaleDrawn`, as `LayoutFor` found it.

	// NOTHING MARKS THE SQUARE ITSELF: no backdrop and no edge line. The owner, 2026-12-16, "That's too much on an
	// overlay map. remove the dark tint background and the legend.", and 2026-12-17, "remove that square border for the
	// overlay map, that should have been removed with the background and legend". The square still sets where the
	// seen floor is clipped and where a mark is held at the edge (`UCataclysmFloorMap::LayoutFor`); only no line is
	// drawn along it.

	const auto DrawRuns = [this, &PlayerCell, &Layout](const TArray<FCataclysmFloorMapRun>& Runs, const TCHAR* Hex, float Opacity)
	{
		FLinearColor Colour = UCataclysmCombatOverlay::ColourFromHex(Hex);
		Colour.A = Opacity;
		for (const FCataclysmFloorMapRun& Run : Runs)
		{
			FBox2D Box = Map::BoxOf(Run, PlayerCell, Layout);
			if (Map::ClipToArea(Box, Layout))
			{
				DrawRect(Colour, static_cast<float>(Box.Min.X), static_cast<float>(Box.Min.Y),
					static_cast<float>(Box.Max.X - Box.Min.X), static_cast<float>(Box.Max.Y - Box.Min.Y));
			}
		}
	};
	DrawRuns(FloorMapRuns, Map::FloorHex, Map::FloorOpacity);
	DrawRuns(FloorMapHouseRuns, Map::HouseHex, Map::HouseOpacity);

	// THE SHAPES, each drawn with `AHUD::DrawLine` or `AHUD::DrawRect`, which need no texture. EVERY LINE OF A SHAPE IS
	// DRAWN DARK AND WIDE FIRST AND IN ITS COLOUR SECOND, so the shape carries a dark rim on any floor, and one line's
	// rim never cuts across another's colour where the two cross, as the X's do.
	const float MarkLine = Map::MarkLinePxAt1080 * Scale;
	const float Rim = Map::MarkOutlinePxAt1080 * Scale;
	FLinearColor RimColour = FLinearColor::Black;
	RimColour.A = Map::MarkOutlineOpacity;
	const auto Lines = [this, MarkLine, Rim, &RimColour](TArrayView<const FVector2D> Ends, const FLinearColor& Colour)
	{
		for (int32 Index = 0; Index + 1 < Ends.Num(); Index += 2)
		{
			// LENGTHENED BY THE RIM AT EACH END, so the line's ends are rimmed as its sides are.
			const FVector2D Along = (Ends[Index + 1] - Ends[Index]).GetSafeNormal() * Rim;
			const FVector2D From = Ends[Index] - Along;
			const FVector2D To = Ends[Index + 1] + Along;
			DrawLine(static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(To.X),
				static_cast<float>(To.Y), RimColour, MarkLine + 2.0f * Rim);
		}
		for (int32 Index = 0; Index + 1 < Ends.Num(); Index += 2)
		{
			DrawLine(static_cast<float>(Ends[Index].X), static_cast<float>(Ends[Index].Y),
				static_cast<float>(Ends[Index + 1].X), static_cast<float>(Ends[Index + 1].Y), Colour, MarkLine);
		}
	};
	const auto Square = [this, &Lines, Rim, &RimColour](const FVector2D& At, float Size, bool bFilled,
														const FLinearColor& Colour)
	{
		const float Half = Size * 0.5f;
		if (bFilled)
		{
			DrawRect(RimColour, static_cast<float>(At.X) - Half - Rim, static_cast<float>(At.Y) - Half - Rim,
				Size + 2.0f * Rim, Size + 2.0f * Rim);
			DrawRect(Colour, static_cast<float>(At.X) - Half, static_cast<float>(At.Y) - Half, Size, Size);
			return;
		}
		const FVector2D A = At + FVector2D(-Half, -Half);
		const FVector2D B = At + FVector2D(Half, -Half);
		const FVector2D C = At + FVector2D(Half, Half);
		const FVector2D D = At + FVector2D(-Half, Half);
		const FVector2D Ends[8] = {A, B, B, C, C, D, D, A};
		Lines(MakeArrayView(Ends), Colour);
	};
	const auto Cross = [&Lines](const FVector2D& At, float Size, const FLinearColor& Colour)
	{
		const float Half = Size * 0.5f;
		const FVector2D Ends[4] = {At + FVector2D(-Half, -Half), At + FVector2D(Half, Half),
								   At + FVector2D(-Half, Half), At + FVector2D(Half, -Half)};
		Lines(MakeArrayView(Ends), Colour);
	};
	const auto Diamond = [&Lines](const FVector2D& At, float Size, const FLinearColor& Colour)
	{
		FVector2D Corners[4];
		Map::DiamondCorners(At, Size, Corners);
		const FVector2D Ends[8] = {Corners[0], Corners[1], Corners[1], Corners[2],
								   Corners[2], Corners[3], Corners[3], Corners[0]};
		Lines(MakeArrayView(Ends), Colour);
	};
	// A CHEVRON'S TWO LINES, from one arm's end to the tip and from the tip to the other's, as four line ends.
	const auto ChevronEnds = [&Layout](const FVector2D& Tip, float Size, FVector2D OutEnds[4])
	{
		FVector2D Corners[3];
		Map::ChevronCorners(Tip, Layout.Centre, Size, Corners);
		OutEnds[0] = Corners[1];
		OutEnds[1] = Corners[0];
		OutEnds[2] = Corners[0];
		OutEnds[3] = Corners[2];
	};
	const auto Chevron = [&Lines, &ChevronEnds](const FVector2D& Tip, float Size, const FLinearColor& Colour)
	{
		FVector2D Ends[4];
		ChevronEnds(Tip, Size, Ends);
		Lines(MakeArrayView(Ends), Colour);
	};
	// THE ARROW'S COUNT, the map's only words: at the floor panel's body size and scaled with the screen's height as the
	// shapes are, outlined as every HUD word is and with a shadow under the outline.
	const float MapTextScale = Map::CountTextScale; // `MeasureTextCentred` and `DrawOutlinedText` multiply in the scale.
	const auto MapText = [this, Scale](const FString& Text, const FLinearColor& Colour, float Left, float Top,
									   float WordScale)
	{
		FLinearColor Shadow = FLinearColor::Black;
		Shadow.A = Map::TextShadowOpacity;
		const float Drop = Map::TextShadowPxAt1080 * Scale;
		DrawText(Text, Shadow, Left + Drop, Top + Drop, OverlayFont(), WordScale * TextScale * HudScale);
		DrawOutlinedText(Text, Colour, Left, Top, WordScale);
	};
	// A MARK HELD AT THE EDGE CARRIES A CHEVRON JUST OUTSIDE IT, pointing away from the player, so it reads as "that
	// way" and not as "here".
	const auto EdgeChevron = [&Chevron, &Layout, Scale](const FVector2D& At, bool bOnTheEdge, float MarkSize,
														const FLinearColor& Colour)
	{
		if (!bOnTheEdge)
		{
			return;
		}
		const float Size = Map::EdgeChevronPxAt1080 * Scale;
		const FVector2D Out = (At - Layout.Centre).GetSafeNormal();
		Chevron(At + Out * (MarkSize * 0.5f + Size + 2.0f * Scale), Size, Colour);
	};

	// THE WAY SUPPLY LINES' WAGON HAS YET TO ROLL, a thin line under every mark, over floor nobody has seen too: the player sees
	// that a detour is meant.
	const TArray<FVector2D> WagonWay = Map::SupplyWagonWayToMark(*Mode);
	for (int32 Index = 1; Index < WagonWay.Num(); ++Index)
	{
		FVector2D From = Map::ScreenOf(WagonWay[Index - 1], PlayerCell, Layout);
		FVector2D To = Map::ScreenOf(WagonWay[Index], PlayerCell, Layout);
		if (Map::ClipLineToArea(From, To, Layout))
		{
			DrawLine(static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(To.X), static_cast<float>(To.Y),
				UCataclysmCombatOverlay::ColourFromHex(Map::SupplyWagonHex), Map::SupplyWagonWayPxAt1080 * Scale);
		}
	}

	// THE STAIRS, once their cell has been seen or after five minutes on the floor: an outline while something seals
	// them and filled once they are open, at the map's edge when they lie beyond it.
	const FLinearColor ExitColour = UCataclysmCombatOverlay::ColourFromHex(Map::ExitHex);
	const FCataclysmFloorMapStairs StairsMark = UCataclysmFloorMap::StairsToMark(*Mode);
	if (StairsMark.bShown)
	{
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(StairsMark.CellPosition, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::ExitMarkerPxAt1080 * Scale;
		Square(At, Size, !StairsMark.bSealed, ExitColour);
		EdgeChevron(At, bOnTheEdge, Size, ExitColour);
	}

	// WHO IS LEFT, by the empire tree's Clean Sweep, and its MARKED PREY, over them. Both 2027-01-01.
	const FLinearColor RestColour = UCataclysmCombatOverlay::ColourFromHex(Map::TheRestHex);
	for (const FVector2D& Where : UCataclysmFloorMap::TheRestToMark(*Mode))
	{
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(Where, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::TheRestMarkerPxAt1080 * Scale;
		Square(At, Size, true, RestColour);
		EdgeChevron(At, bOnTheEdge, Size, RestColour);
	}
	FVector2D PreyCell;
	if (UCataclysmFloorMap::MarkedPreyToMark(*Mode, PreyCell))
	{
		const FLinearColor PreyColour = UCataclysmCombatOverlay::ColourFromHex(Map::MarkedPreyHex);
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(PreyCell, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::MarkedPreyMarkerPxAt1080 * Scale;
		FVector2D Ends[8];
		Map::GunsightEnds(At, Size, Ends);
		Lines(MakeArrayView(Ends), PreyColour);
		Square(At, Map::MarkedPreyMiddlePxAt1080 * Scale, true, PreyColour);
		EdgeChevron(At, bOnTheEdge, Size, PreyColour);
	}

	// WHAT STILL HOLDS THE STAIRS, the owner's request of 2026-12-16: an X where each named thing stands, and the arrow
	// towards the nearest counted creature once few are left, with how many.
	const FLinearColor ObjectiveColour = UCataclysmCombatOverlay::ColourFromHex(Map::ObjectiveHex);
	const FCataclysmFloorMapObjectives Objectives = UCataclysmFloorMap::ObjectivesToMark(*Mode, PlayerCell);
	for (const FVector2D& Where : Objectives.Marks)
	{
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(Where, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::ObjectiveMarkerPxAt1080 * Scale;
		Cross(At, Size, ObjectiveColour);
		EdgeChevron(At, bOnTheEdge, Size, ObjectiveColour);
	}
	for (const FCataclysmFloorMapObjectives::FWeapon& Weapon : Objectives.Weapons)
	{
		// A SQUARE FOR EACH WEAPON OF WAR'S SIEGE: full while it stands, and crossed out and pale once it is destroyed.
		const FLinearColor Colour = Weapon.bDestroyed ? FLinearColor(0.45f, 0.45f, 0.45f, 0.9f) : ObjectiveColour;
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(Weapon.Where, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::ObjectiveMarkerPxAt1080 * Scale;
		Square(At, Size, !Weapon.bDestroyed, Colour);
		if (Weapon.bDestroyed)
		{
			Cross(At, Size * 1.3f, Colour);
		}
		else
		{
			EdgeChevron(At, bOnTheEdge, Size, Colour);
		}
	}
	if (Objectives.bArrow)
	{
		const FVector2D Tip = Map::EdgePointToward(Objectives.ArrowToward, PlayerCell, Layout);
		const FVector2D Out = (Tip - Layout.Centre).GetSafeNormal();
		const float Size = Map::ArrowPxAt1080 * Scale;
		// BOTH CHEVRONS IN ONE CALL, so the second's rim does not cut across the first's colour.
		FVector2D Ends[8];
		ChevronEnds(Tip, Size, Ends);
		ChevronEnds(Tip - Out * (Size * 0.5f), Size, Ends + 4);
		Lines(MakeArrayView(Ends), ObjectiveColour);
		const FVector2D Label = Tip - Out * (Size * 2.5f);
		const FString Count = FString::Printf(TEXT("%d left"), Objectives.StillNeeded);
		const FBox2D Measured = MeasureTextCentred(Count, static_cast<float>(Label.X), 0.0f, MapTextScale);
		// THE COUNT IN WHITE, the arrow in red: red was the weakest thing on the map (2026-12-16).
		MapText(Count, UCataclysmCombatOverlay::ColourFromHex(Map::PlayerHex), static_cast<float>(Measured.Min.X),
				static_cast<float>(Label.Y - (Measured.Max.Y - Measured.Min.Y) * 0.5), MapTextScale);
	}

	// FUNEREAL PROCESSION'S COFFIN, issue #3025: its outline where it is now, so a player can choose to go after it.
	FVector2D CoffinCell;
	if (UCataclysmFloorMap::ProcessionToMark(*Mode, CoffinCell))
	{
		const FLinearColor CoffinColour = UCataclysmCombatOverlay::ColourFromHex(Map::ProcessionHex);
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(CoffinCell, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::ProcessionMarkerPxAt1080 * Scale;
		FVector2D Corners[6];
		Map::CoffinCorners(At, Size, Corners);
		FVector2D Ends[12];
		for (int32 Side = 0; Side < 6; ++Side)
		{
			Ends[Side * 2] = Corners[Side];
			Ends[Side * 2 + 1] = Corners[(Side + 1) % 6];
		}
		Lines(MakeArrayView(Ends), CoffinColour);
		EdgeChevron(At, bOnTheEdge, Size, CoffinColour);
	}

	// SUPPLY LINES' WAGON, its outline where it is now: the player must come back to it wherever they are.
	FVector2D WagonCell;
	if (UCataclysmFloorMap::SupplyWagonToMark(*Mode, WagonCell))
	{
		const FLinearColor WagonColour = UCataclysmCombatOverlay::ColourFromHex(Map::SupplyWagonHex);
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(WagonCell, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::SupplyWagonMarkerPxAt1080 * Scale;
		FVector2D Ends[24];
		Map::WagonEnds(At, Size, Ends);
		Lines(MakeArrayView(Ends), WagonColour);
		EdgeChevron(At, bOnTheEdge, Size, WagonColour);
	}

	// DROPS OF LEGENDARY RARITY AND ABOVE, issue #3031: a diamond in its rarity's colour, over the floor and the stairs
	// and under the player, rarest last. Held at the map's edge when it lies beyond it, as the stairs are.
	for (const FCataclysmFloorMapDrop& Mark : UCataclysmFloorMap::DropsToMark(GetWorld(), *Floor))
	{
		bool bOnTheEdge = false;
		const FVector2D At = Map::MarkerAt(Mark.CellPosition, PlayerCell, Layout, bOnTheEdge);
		const float Size = Map::DropMarkerPxAt1080 * Scale;
		Diamond(At, Size, Mark.Colour);
		EdgeChevron(At, bOnTheEdge, Size, Mark.Colour);
	}

	// THE PLAYER, AT THE CENTRE, pointing the way they face: the triangle's three edges, with `AHUD::DrawLine`, which
	// needs no texture.
	FVector2D Corners[3];
	Map::FacingTriangle(Layout.Centre, Body->GetActorRotation().Yaw, Map::PlayerMarkerPxAt1080 * Scale, Corners);
	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(Map::PlayerHex);
	for (int32 Edge = 0; Edge < 3; ++Edge)
	{
		const FVector2D& From = Corners[Edge];
		const FVector2D& To = Corners[(Edge + 1) % 3];
		DrawLine(static_cast<float>(From.X), static_cast<float>(From.Y), static_cast<float>(To.X),
			static_cast<float>(To.Y), Ink, 2.0f * Scale);
	}
}

void ACataclysmHUD::DrawSkillBar()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, SkillBar);
	const APawn* Pawn = GetOwningPawn();
	if (!Pawn || !Canvas)
	{
		return;
	}

	TArray<FCataclysmSkillBarSlot> Slots = UCataclysmSkillBar::Read(Pawn, /*bWithThePopupsFacts=*/false);
	if (Slots.Num() == 0)
	{
		return;
	}

	// ONE SCALE FOR EVERY SIZE ON THE BAR, the one the click on a box asks too: see `UCataclysmSkillBar::ScaleFor`.
	const float Scale = UCataclysmSkillBar::ScaleFor(Canvas->SizeX, Canvas->SizeY);
	const float Size = UCataclysmSkillBar::BoxSizePx * Scale;
	const FLinearColor Edge =
		UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::BoxEdgeHex);
	const auto Measure = [this](const FString& Text, float Sized) { return MeasureAtSize(Text, Sized); };

	for (int32 Index = 0; Index < Slots.Num(); ++Index)
	{
		FCataclysmSkillBarSlot& Box = Slots[Index];
		const FVector2D At = UCataclysmSkillBar::BoxOriginFor(
			Index, Slots.Num(), Canvas->SizeX, Canvas->SizeY, Scale);

		// THE DARK EDGE IS DRAWN WIDER THAN THE BOX ON EVERY SIDE, the same trick
		// the health bars use and for the reason recorded on `DrawBar`: the
		// contrast becomes a property of the box rather than of whatever the
		// player happens to be standing on.
		const float EdgeDeep = Box.bAuraOn
			? (UCataclysmSkillBar::AuraBorderPx + UCataclysmSkillBar::AuraEdgePx) * Scale : Px(BarBackingInsetPx);
		DrawRect(Edge, At.X - EdgeDeep, At.Y - EdgeDeep, Size + EdgeDeep * 2.0f, Size + EdgeDeep * 2.0f);

		// THE SKILL'S PICTURE, or the plain box for a skill without one and while its picture loads: no frame waits for it.
		const UTexture2D* const Picture =
			Box.PicturePath.IsEmpty() ? nullptr : FCataclysmReadyAssets::Get<UTexture2D>(*Box.PicturePath);
		if (Picture && Picture->GetResource())
		{
			FCanvasTileItem Tile(At, Picture->GetResource(), FVector2D(Size, Size), UCataclysmSkillBar::PictureTintFor(Box));
			// THE ENGINE'S OWN GREY for a locked one: red, green and blue (1 + 2 + 4) made one brightness (16). It is the
			// mode the texture editor shows a picture's channels with, and needs no material.
			Tile.BlendMode = Box.bLocked ? static_cast<ESimpleElementBlendMode>(SE_BLEND_RGBA_MASK_START + 1 + 2 + 4 + 16)
										 : SE_BLEND_Opaque;
			Canvas->DrawItem(Tile);
		}
		else
		{
			Box.PicturePath.Reset();
			DrawRect(UCataclysmSkillBar::TintFor(Box), At.X, At.Y, Size, Size);
		}

		// THE WAIT IS A DARK SWEEP THAT DRAINS FROM THE TOP, so the box uncovers
		// itself as the wait runs down and a glance says how much is left without
		// reading the number.
		const float Waiting = UCataclysmSkillBar::CooldownFractionFor(
			Box.CooldownRemaining, Box.CooldownDuration);

		if (Waiting > 0.0f)
		{
			DrawRect(UCataclysmCombatOverlay::ColourFromHex(
						 UCataclysmSkillBar::CoolingHex),
					 At.X, At.Y, Size, Size * Waiting);
		}

		const FLinearColor Ink = FLinearColor::White;

		// THE SKILL'S LEVEL BAR ALONG THE FOOT, for a skill that levels. Issue #2764. The bar is the character's own
		// experience bar's colour, so the two read as one kind of thing; the pop-up says the level in words.
		if (Box.SkillLevel > 0)
		{
			DrawRect(UCataclysmCombatOverlay::ColourFromHex(UCataclysmExperienceBar::FillHex), At.X,
					 At.Y + Size - UCataclysmSkillBar::LevelBarPx * Scale,
					 Size * FMath::Clamp(Box.SkillLevelFraction, 0.0f, 1.0f), UCataclysmSkillBar::LevelBarPx * Scale);
		}

		// AN AURA THAT IS ON: a border round its box and a glow over the picture's rim, under every word of the box. By real
		// time, so it breathes while the game is paused too. 2026-12-24.
		if (Box.bAuraOn)
		{
			for (const FCataclysmBoxGlowPart& Part :
				 UCataclysmSkillBar::AuraBorderFor(At, Scale, Pawn->GetWorld()->GetRealTimeSeconds()))
			{
				const FVector2D Wide = Part.Where.GetSize();
				DrawRect(Box.AuraColour.CopyWithNewOpacity(Part.Strength), Part.Where.Min.X, Part.Where.Min.Y, Wide.X, Wide.Y);
			}
		}

		if (UCataclysmSkillBar::LockIsDrawn(Box))
		{
			const FCataclysmSkillBoxLock Lock = UCataclysmSkillBar::LockFor(At, Scale);
			const auto Fill = [this](const FLinearColor& Colour, const FBox2D& Part)
			{ DrawRect(Colour, Part.Min.X, Part.Min.Y, Part.GetSize().X, Part.GetSize().Y); };
			for (const FBox2D& Part : Lock.Iron)
			{
				Fill(Edge, Part.ExpandBy(Scale));
			}
			for (const FBox2D& Part : Lock.Iron)
			{
				Fill(UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::LockIronHex), Part);
			}
			Fill(Edge, Lock.Hole);
		}

		// EVERY PIECE OF TEXT IN A MEASURED PLACE OF ITS OWN, 2026-12-16: the key along the top, the seconds left in
		// the middle where the eye already is while waiting, the skill's level (issue #2764) in the bottom left corner,
		// the uses held (issue #1833) and the wisps a Soul Snare banks (DTH-WND-P-7) in the bottom right, and the
		// skill's name in up to two lines under the box. See `UCataclysmSkillBar::BoxTextFor`. Until then each was
		// placed by a pixel offset, and the level was drawn on the key's line, reading "1RMB".
		const FCataclysmSkillBoxText Text = UCataclysmSkillBar::BoxTextFor(Box, At, Measure, Scale);
		for (const FCataclysmPlacedText* Piece : {&Text.Key, &Text.Wait, &Text.Level, &Text.Uses})
		{
			DrawPlaced(*Piece, Ink);
		}
		for (const FCataclysmPlacedText& Line : Text.Name)
		{
			DrawPlaced(Line, Ink);
		}
	}

	// AND IN WORDS WHEN EVERY ONE OF THEM IS LOCKED. Issue #1810. Six boxes
	// changing colour is a signal to a player looking at the bar, and the
	// complaint this answers is from one who is not: a key pressed, nothing
	// happening, and no reason given reads as the game having stopped working.
	//
	// NO NEW SURFACE, WHICH WAS THE CONDITION THIS WAS BUILT UNDER. It is another
	// caller of `DrawTextCentred`, the same helper the rarity names and the
	// cooldown figures already use. There is no notice or banner system in this
	// module and this change does not start one.
	//
	// ABOVE THE BAR AND CENTRED ON IT, so it sits where the boxes it explains
	// are and not over the middle of the fight. Drawn in the stack below.
	const FString Locked =
		UCataclysmSkillBar::EverySkillIsLocked(Slots) ? UCataclysmSkillBar::LockedNotice() : FString();

	// AND THE NEXT-USE CHARGES HELD, ABOVE THE BAR. Issue #1833, phase 2: a
	// held charge nothing shows cannot be judged in play. Drawn in the stack below.
	FString NextUse;
	if (const UCataclysmAbilitySystemComponent* Cataclysm =
			Cast<const UCataclysmAbilitySystemComponent>(
				UCataclysmTargeting::AbilitySystemOf(Pawn)))
	{
		float SkillPercent = 0.0f;
		float AttackPercent = 0.0f;
		int32 SkillCount = 0;
		int32 AttackCount = 0;
		Cataclysm->NextUseChargesByKind(SkillPercent, SkillCount,
										AttackPercent, AttackCount);
		// AND OWN STACKS, one entry per enchantment. Issue #1833.
		TArray<FString> OwnStacks;
		for (const UCataclysmAbilitySystemComponent::FHeldOwnStacks& Held :
			 Cataclysm->OwnStacksByEnchantment())
		{
			OwnStacks.Add(UCataclysmSkillBar::OwnStacksEntry(
				Held.Stats, Held.Held, Held.Cap, Held.bConsecutiveHits));
		}
		// AND EVERY "EVERY Nth" COUNT, after them. Issue #1833, phase 2.
		for (const UCataclysmAbilitySystemComponent::FHeldNthCount& Held :
			 Cataclysm->NthCountsForDisplay())
		{
			OwnStacks.Add(UCataclysmSkillBar::NthEntry(Held.Kind, Held.Count, Held.EveryNth));
		}
		// AND NOTHING WASTED'S STORE ON THE SAME LINE, AND FOLLOW THROUGH'S WAIT.
		// Issue #1515.
		TArray<FString> Parts;
		for (const FString& Part :
			 {UCataclysmSkillBar::NextUseLine(
				  SkillPercent, SkillCount, AttackPercent, AttackCount,
				  Cataclysm->NextUseEffectivenessHeld(), OwnStacks),
			  UCataclysmSkillBar::StoredDamageLine(Cataclysm->StoredMitigatedDamageNow()),
			  // AND THE TWO STORES OF ABSORBED DAMAGE, each its own entry. Ruled
			  // 2026-10-07.
			  UCataclysmSkillBar::StoredAttackDamageLine(
				  Cataclysm->StoredShieldAbsorbedDamageNow(), TEXT("shield")),
			  UCataclysmSkillBar::StoredAttackDamageLine(
				  Cataclysm->StoredSpellAbsorbedDamageNow(), TEXT("spell")),
			  // AND WHAT THE NEXT SPELL'S COOLDOWN WILL LOSE. Issue #1833.
			  UCataclysmSkillBar::NextSpellCooldownLine(
				  Cataclysm->NextSpellCooldownSecondsHeld()),
			  UCataclysmSkillBar::FollowThroughLine(Cataclysm->FollowThroughSecondsLeft()),
			  // AND THE BASIC ATTACK'S GADGET, while that slot is converted: the bar has no box for it. Ruled
			  // 2026-10-16, skill gadgets stack 2 (item 6).
			  UCataclysmSkillBar::BasicGadgetTextOf(Pawn),
			  // AND THE BASIC ATTACK'S TRAP, while that slot is converted into one. Ruled 2026-10-21, traps layer 2 (L2).
			  UCataclysmSkillBar::BasicTrapTextOf(Pawn),
			  // AND THE SIPHON, for a character holding it: how many enemies are in it and its radius. The Death
			  // trees' slice C2 (2026-11-25); every system has a basic interface.
			  FCataclysmSiphon::DisplayLine(Cataclysm),
			  // AND WADE IN: how many enemies are near and what each takes a second. The owner's Ravager tree edit,
			  // 2026-12-21.
			  FCataclysmWadeIn::DisplayLine(Cataclysm),
			  // AND THE MAW'S BELLY: how many meals are in it and when the next is digested (2026-12-22).
			  UCataclysmBelly::DisplayLine(Cataclysm),
			  // AND WHETHER ITS NEXT HIT ON LARGE PREY SPENDS THE BAR (2026-12-22).
			  UCataclysmMawPrey::DisplayLine(Cataclysm),
			  // AND WHAT IT HAS JUST EATEN OF THE GEAR THAT DROPPED (2026-12-22).
			  UCataclysmMawGear::DisplayLine(Cataclysm),
			  // AND WHAT AUTO-LOOT HAS JUST SOLD OR DISMANTLED (2026-12-30).
			  FCataclysmAutoLoot::DisplayLine(Cataclysm),
			  // AND THE ENEMY MODIFIERS WORN, each with its seconds left. Wearer of the Dead, the Death trees' slice C4d3
			  // (2026-11-25), as ruled (W6).
			  UCataclysmFervour::WornModifiersLine(Cataclysm)})
		{
			if (!Part.IsEmpty())
			{
				Parts.Add(Part);
			}
		}
		NextUse = FString::Join(Parts, TEXT("   "));
	}

	// THE LINES ABOVE THE BAR, ONE STACK, each its own measured height above the one below it (2026-12-16): what the
	// boxes need nearest the boxes ("R: Ultimate needs 50 Fervour", issue #1478; a skill gadget's or trap's words,
	// rulings S10, M7 and T8), then the locked notice, then the next-use line. Until then each sat a fixed number of
	// pixels above the bar, fewer than one line of text, and the "needs Fervour" words were drawn over the keys.
	{
		const FVector2D First = UCataclysmSkillBar::BoxOriginFor(0, Slots.Num(), Canvas->SizeX, Canvas->SizeY, Scale);
		const FLinearColor Notice = UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::LockedNoticeInkHex);
		const TArray<FCataclysmPlacedText> Stack = UCataclysmSkillBar::StackAboveUnlessTheMapIsDrawn(
			IsTheFloorMapDrawn(),
			{MakeTuple(UCataclysmSkillBar::BoxNoticesLine(Slots), UCataclysmSkillBar::EdgeScaleMost),
			 MakeTuple(Locked, SkillBarLockedNoticeScale), MakeTuple(NextUse, SkillBarNextUseScale)},
			Canvas->SizeX * 0.5f, static_cast<float>(First.Y), Measure, Scale);
		const FLinearColor Inks[] = {FLinearColor::White, Notice, Notice};
		for (int32 Line = 0; Line < Stack.Num() && Line < UE_ARRAY_COUNT(Inks); ++Line)
		{
			DrawPlaced(Stack[Line], Inks[Line]);
		}
	}

	// AND THE KEY THAT OPENS THE SKILL SCREEN, to the right of the bar and centred on the boxes' height. Issue #837
	// slice 2, the owner's Q3. Moved there from above the first box on 2026-12-16, out of the lines stacked above the
	// bar: see `UCataclysmSkillBar::ScreenHintFor`.
	DrawPlaced(UCataclysmSkillBar::ScreenHintFor(Slots.Num(), Canvas->SizeX, Canvas->SizeY, Measure, Scale),
			   FLinearColor::White);

	// AND, WHILE THE CURSOR IS OVER A BOX, WHAT THAT SKILL IS AND DOES. Issue #1193. The cursor is shown throughout
	// play (`ACataclysmPlayerController` sets `bShowMouseCursor`, and click-to-move reads `GetMousePosition` the same
	// way), so the box under it is found each frame. Drawn last, so nothing on the bar covers it.
	const APlayerController* Viewer = GetOwningPlayerController();
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	const int32 Pictured = GCataclysmSkillPopupPictured.GetValueOnGameThread() - 1;
	if (Pictured >= 0 || (Viewer && Viewer->GetMousePosition(MouseX, MouseY)))
	{
		const int32 Hovered = Pictured >= 0 ? Pictured
											: UCataclysmSkillBar::BoxUnder(FVector2D(MouseX, MouseY), Slots.Num(),
																		   Canvas->SizeX, Canvas->SizeY, Scale);
		// WHAT ONLY A POP-UP SAYS IS READ ONLY WHILE ONE IS SHOWN. Issue #3032.
		const TArray<FCataclysmSkillBarSlot> Told =
			Slots.IsValidIndex(Hovered) ? UCataclysmSkillBar::Read(Pawn) : TArray<FCataclysmSkillBarSlot>();
		if (Told.IsValidIndex(Hovered))
		{
			DrawSkillPopup(Told[Hovered],
						   UCataclysmSkillBar::BoxOriginFor(Hovered, Slots.Num(), Canvas->SizeX, Canvas->SizeY, Scale));
		}
	}
}

void ACataclysmHUD::DrawSkillPopup(const FCataclysmSkillBarSlot& Slot, const FVector2D& BoxOrigin)
{
	DrawPopupLinesAbove(UCataclysmSkillBar::PopupLinesFor(Slot), BoxOrigin);
}

void ACataclysmHUD::DrawPopupLinesAbove(const TArray<FString>& Lines, const FVector2D& Origin)
{
	if (Lines.IsEmpty() || !Canvas)
	{
		return;
	}

	// MEASURED FIRST, so the backing fits the widest line and the pop-up can be kept on the screen.
	float Widest = 0.0f;
	float LineHeight = 0.0f;
	for (const FString& Line : Lines)
	{
		const FBox2D Size = MeasureTextCentred(Line, 0.0f, 0.0f, SkillBarNameScale);
		Widest = FMath::Max(Widest, Size.GetSize().X);
		LineHeight = FMath::Max(LineHeight, Size.GetSize().Y);
	}
	const float Width = Widest + Px(SkillPopupPaddingPx) * 2.0f;
	const float Height = Lines.Num() * LineHeight + (Lines.Num() - 1) * Px(SkillPopupLineGapPx) + Px(SkillPopupPaddingPx) * 2.0f;

	// ABOVE THE BOX, clear of the Fervour and gadget lines drawn just over it, and held inside the screen's edges.
	const float Left = FMath::Clamp(Origin.X, 0.0f, FMath::Max(0.0f, Canvas->SizeX - Width));
	const float Top = FMath::Max(0.0f, Origin.Y - Px(SkillPopupGapAboveBoxPx) - Height);

	DrawRect(UCataclysmCombatOverlay::ColourFromHex(UCataclysmSkillBar::BoxEdgeHex), Left, Top, Width, Height);
	float Y = Top + Px(SkillPopupPaddingPx);
	for (const FString& Line : Lines)
	{
		DrawOutlinedText(Line, FLinearColor::White, Left + Px(SkillPopupPaddingPx), Y, SkillBarNameScale);
		Y += LineHeight + Px(SkillPopupLineGapPx);
	}
}

void ACataclysmHUD::DrawPlayerVitals()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, PlayerVitals);
	const APawn* Pawn = GetOwningPawn();
	if (!Pawn)
	{
		return;
	}

	float Health = 0.0f;
	float MaxHealth = 0.0f;
	if (!UCataclysmCombatOverlay::VitalsOf(Pawn, Health, MaxHealth))
	{
		// NO ABILITY SYSTEM YET IS A NORMAL FRAME, not a fault. The player's
		// lives on its player state, and on a client that arrives by
		// replication some frames after the pawn does.
		return;
	}

	// STACKED UPWARD FROM THE BOTTOM LEFT CORNER, the level and experience bar
	// nearest the corner and health above it. Health is the one a player looks
	// at while being hit, so it is the one that does not move when a bar above
	// it appears or disappears.
	float Top = Canvas->SizeY - Px(PlayerBarMarginPx) - Px(PlayerBarHeightPx);

	// THE LEVEL AND THE EXPERIENCE INTO IT, LOWEST. Issue #2744, the owner's
	// ruling of 2026-11-18: "The HUD gains a level and experience bar". The
	// lowest row, a judgement of the session that built it, so that no bar that
	// comes and goes moves it. `UCataclysmExperienceBar` decides its fill and
	// its words.
	//
	// ITS ROW IS KEPT WHETHER OR NOT IT IS DRAWN, so health is never moved by
	// a player state arriving a frame after the ability system.
	int32 Level = 0;
	int64 ExperienceIntoLevel = 0;
	if (UCataclysmExperienceBar::LevelOf(Pawn, Level, ExperienceIntoLevel))
	{
		DrawBar(Px(PlayerBarMarginPx), Top, Px(PlayerBarWidthPx), Px(PlayerBarHeightPx),
				UCataclysmExperienceBar::FractionFor(Level, ExperienceIntoLevel),
				UCataclysmCombatOverlay::ColourFromHex(UCataclysmExperienceBar::FillHex), 1.0f);
		DrawPoolText(UCataclysmExperienceBar::TextFor(Level, ExperienceIntoLevel), FString(),
					 FBox2D(FVector2D(Px(PlayerBarMarginPx), Top),
							FVector2D(Px(PlayerBarMarginPx) + Px(PlayerBarWidthPx), Top + Px(PlayerBarHeightPx))),
					 0.0f);
	}
	Top -= Px(PlayerBarHeightPx) + Px(PlayerBarGapPx);

	DrawPlayerPool(Top, Health, MaxHealth,
				   UCataclysmCombatOverlay::HealthFillHex,
				   UCataclysmCombatOverlay::HealthReservedOf(Pawn),
				   /*ReservedHex=*/nullptr, /*bLabelReserved=*/false,
				   UCataclysmCombatOverlay::HealthCountedOf(Pawn));
	HealthBarLast = PoolBarLast;
	HealthTextLast = PoolTextLast;

	// MANA NEXT, AND ALWAYS. Every class has a mana pool -- the design's stat
	// table gives all three Demonic classes one -- so unlike the shield below
	// there is no case where the bar would be permanently empty and meaningless.
	//
	// IT IS HERE BECAUSE ITS ABSENCE HID A BUG. Issue #653: mana was spent and
	// never returned, so every ability became permanently refused, and it was
	// reported as "sometimes all of my abilities just become disabled" because
	// nothing on screen said the pool was empty.
	float Mana = 0.0f;
	float MaxMana = 0.0f;
	if (UCataclysmCombatOverlay::ManaOf(Pawn, Mana, MaxMana) && MaxMana > 0.0f)
	{
		Top -= Px(PlayerBarHeightPx) + Px(PlayerBarGapPx);
		// AND WHAT HELD AURAS RESERVE, AS A DARK BAND WITH ITS FIGURE, since 2026-11-27: a mana reserve decides
		// whether the next aura can be switched on, as a Fervour reserve decides the next summon, so the number is
		// shown in a fight as that one is.
		DrawPlayerPool(Top, Mana, MaxMana,
					   UCataclysmCombatOverlay::ManaFillHex,
					   UCataclysmCombatOverlay::ManaReservedOf(Pawn),
					   UCataclysmCombatOverlay::ManaReservedHex, /*bLabelReserved=*/true);
	}

	// THE ENERGY SHIELD LAST AND ONLY WHEN THERE IS ONE. A class with no energy
	// shield is a design position rather than an error state --
	// UCataclysmVitalAttributeSet::PreAttributeChange says so -- and a bar
	// permanently at zero would say the opposite.
	//
	// AND THE TEMPORARY ABSORB IS A SECOND SEGMENT ON THE SAME BAR, at its
	// right-hand end, in its own colour. The project owner, 2026-10-07: it is
	// separate from the energy shield. Ruled the same day: a second segment on
	// the shield bar. The bar's whole length then stands for the maximum shield
	// and the absorb together, so the shield's fill can never reach the segment.
	// A character with no energy shield holding an absorb gets the bar too, all
	// of it segment. With nothing held the bar is drawn exactly as before.
	float Shield = 0.0f;
	float MaxShield = 0.0f;
	const bool bHasShield = UCataclysmCombatOverlay::ShieldOf(Pawn, Shield, MaxShield)
		&& MaxShield > 0.0f;
	const float Absorb = UCataclysmCombatOverlay::TemporaryAbsorbOf(Pawn);
	// THE ABSORB'S POP-UP, FOUND HERE AND DRAWN LAST in this function, so the bars and the list drawn above the shield
	// bar after it do not cover it. Issue #3035.
	TArray<FString> AbsorbPopup;
	float AbsorbBarTop = 0.0f;
	if (bHasShield && Absorb <= 0.0f)
	{
		Top -= Px(PlayerBarHeightPx) + Px(PlayerBarGapPx);
		DrawPlayerPool(Top, Shield, MaxShield,
					   UCataclysmCombatOverlay::ShieldFillHex);
	}
	else if (Absorb > 0.0f)
	{
		Top -= Px(PlayerBarHeightPx) + Px(PlayerBarGapPx);
		const float ShieldHeld = bHasShield ? Shield : 0.0f;
		const float ShieldTop = bHasShield ? MaxShield : 0.0f;
		const float Segment =
			UCataclysmCombatOverlay::AbsorbSegmentFractionFor(Absorb, ShieldTop);
		DrawBar(Px(PlayerBarMarginPx), Top, Px(PlayerBarWidthPx), Px(PlayerBarHeightPx),
				UCataclysmCombatOverlay::BarFractionFor(ShieldHeld, ShieldTop + Absorb),
				UCataclysmCombatOverlay::ColourFromHex(
					UCataclysmCombatOverlay::ShieldFillHex), 1.0f);
		DrawBar(Px(PlayerBarMarginPx) + Px(PlayerBarWidthPx) * (1.0f - Segment), Top,
				Px(PlayerBarWidthPx) * Segment, Px(PlayerBarHeightPx), 1.0f,
				UCataclysmCombatOverlay::ColourFromHex(
					UCataclysmCombatOverlay::TemporaryAbsorbFillHex), 1.0f);
		DrawPoolText(UCataclysmCombatOverlay::ShieldBarTextFor(ShieldHeld, ShieldTop, Absorb,
															   UCataclysmCombatOverlay::LeechAbsorbOf(Pawn),
															   UCataclysmCombatOverlay::CriticalStrikesFillTheBarrierOf(Pawn)
																   || UCataclysmCombatOverlay::HealingFillsTheBarrierOf(Pawn)),
					 FString(),
					 FBox2D(FVector2D(Px(PlayerBarMarginPx), Top),
							FVector2D(Px(PlayerBarMarginPx) + Px(PlayerBarWidthPx), Top + Px(PlayerBarHeightPx))),
					 0.0f);

		// AND, WHILE THE CURSOR IS ON THE BAR, WHERE THE ABSORB COMES FROM. Issue #3035, the owner's report of
		// 2026-12-02: "I have no idea what this +absorbed thing is ... or how i'm getting it." The cursor is read as the
		// skill bar's pop-up reads it.
		const APlayerController* Viewer = GetOwningPlayerController();
		float MouseX = 0.0f;
		float MouseY = 0.0f;
		if (Viewer && Viewer->GetMousePosition(MouseX, MouseY)
			&& UCataclysmCombatOverlay::IsOverBar(FVector2D(MouseX, MouseY), Px(PlayerBarMarginPx), Top, Px(PlayerBarWidthPx),
												  Px(PlayerBarHeightPx)))
		{
			AbsorbPopup = UCataclysmCombatOverlay::AbsorbPopupLinesOf(Pawn);
			AbsorbBarTop = Top;
		}
	}

	// AND FERVOUR ON TOP, ONLY FOR A CHARACTER THAT CAN MOVE IT. Issue #954.
	// The design has listed it as a player resource bar since section XIII was
	// written, and the project owner's standing rule of 2026-08-24 is that a
	// system they cannot see in game is not finished.
	//
	// `FervourOf` REFUSES A CHARACTER WITH NO GENERATOR AND NOTHING RESERVED,
	// which is why there is no maximum check here as there is on the two above.
	// Every class has a pool of 100 and almost no character has a way to fill it,
	// so a check on the maximum would draw a bar that could only ever read zero.
	// As it stands the bar appearing is the confirmation that a generator node
	// worked, or that something the character commands holds part of the pool
	// back (issue #2787), which the reserved section then shows.
	//
	// ON TOP RATHER THAN BESIDE HEALTH, because health must not move when a bar
	// above it appears: it is the one a player watches while being hit.
	float Fervour = 0.0f;
	float MaxFervour = 0.0f;
	const float ReservedFervour = UCataclysmCombatOverlay::ReservedFervourOf(Pawn);
	if (UCataclysmCombatOverlay::FervourOf(Pawn, Fervour, MaxFervour)
		&& MaxFervour + ReservedFervour > 0.0f)
	{
		Top -= Px(PlayerBarHeightPx) + Px(PlayerBarGapPx);
		DrawPlayerPool(Top, Fervour, MaxFervour + ReservedFervour,
					   UCataclysmCombatOverlay::FervourFillHex, ReservedFervour,
					   UCataclysmCombatOverlay::ReservedFervourHex,
					   /*bLabelReserved=*/true, UCataclysmCombatOverlay::FervourCountedOf(Pawn));
	}

	// AND EVERYTHING AFFECTING THE PLAYER, ABOVE THE BARS, IN ONE LIST. Issue #1591, ruled 2026-11-01 by the
	// coordinating session. Until then this function drew fourteen texts one by one -- Feared, Maddened, the four
	// tagged debuffs, Withering and Withered, Touch of Nothing and Negated, the held buff, the immunities, the kept
	// stacks and what is owed -- and a bleed, a burn, a knockdown, a pin, a stagger, every other named debuff, every
	// buff and Forced March's stacks were drawn nowhere. `UCataclysmPlayerEffects` builds the list, those fourteen
	// texts included and each by its own function, so nothing is drawn twice.
	//
	// DEBUFFS FIRST IN RED, THEN BUFFS IN WHITE, at most `MostShown` lines and then "+N more". READ TOP DOWN, the
	// last line sitting where the first of the old texts did, just above the bars: a judgement, so the list reads
	// in its own order rather than upward. Polled each frame like everything else here.
	const TArray<FCataclysmPlayerEffect> Shown =
		UCataclysmPlayerEffects::ShownFrom(UCataclysmPlayerEffects::EntriesFor(Pawn));
	const float LineStep = Px(PlayerBarHeightPx) + Px(PlayerBarGapPx);
	float LineTop = Top - LineStep * Shown.Num();
	for (const FCataclysmPlayerEffect& Entry : Shown)
	{
		DrawTextCentred(UCataclysmPlayerEffects::TextFor(Entry),
						UCataclysmCombatOverlay::ColourFromHex(Entry.bDebuff ? UCataclysmPlayerEffects::DebuffInkHex
																				: UCataclysmPlayerEffects::BuffInkHex),
						Px(PlayerBarMarginPx) + Px(PlayerBarWidthPx) * 0.5f, LineTop, 1.0f);
		LineTop += LineStep;
	}

	// AND THE ABSORB'S POP-UP, ABOVE THE SHIELD BAR, OVER EVERYTHING ELSE HERE. Issue #3035.
	DrawPopupLinesAbove(AbsorbPopup, FVector2D(Px(PlayerBarMarginPx), AbsorbBarTop));
}

TArray<ACataclysmHUD::FOverhead> ACataclysmHUD::FindOverheads()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, FindOverheads);
	TArray<FOverhead> Found;
	UWorld* World = GetWorld();
	if (!World || !Canvas)
	{
		return Found;
	}

	const AActor* LocalPawn = GetOwningPawn();
	const FVector2D ScreenSize(Canvas->SizeX, Canvas->SizeY);
	const float LineHeight = static_cast<float>(
		MeasureTextCentred(TEXT("A"), 0.0f, 0.0f, UCataclysmCombatOverlay::RarityNameScale).GetSize().Y);
	const float ReachPx = OverheadReach(LineHeight, HudScale);
	for (TActorIterator<ACataclysmCharacterBase> It(World); It; ++It)
	{
		const ACataclysmCharacterBase* Character = *It;
		if (!UCataclysmCombatOverlay::IsOverheadBarCandidate(Character, LocalPawn))
		{
			continue;
		}

		// OVER THE BODY AS IT IS SEEN, which slides after a push has moved the enemy.
		const FVector Anchor = FCataclysmBodySlide::SeenAt(*Character)
			+ FVector(0.0f, 0.0f, UCataclysmCombatOverlay::AnchorHeightFor(Character));

		// THE DEPTH IS THE PROJECTION'S OWN ANSWER and not a clamped one, since false is passed. The engine's own
		// AHUD::GetActorsInSelectionRectangle uses the other combination.
		const FVector Screen = Project(Anchor, /*bClampToZeroPlane=*/false);
		if (UCataclysmCombatOverlay::CanReachTheScreen(Screen, ScreenSize, ReachPx))
		{
			Found.Add({Character, FVector2D(Screen.X, Screen.Y)});
		}
	}
	CSV_CUSTOM_STAT(CataclysmHud, NearTheScreen, Found.Num(), ECsvCustomStatOp::Set);
	return Found;
}

void ACataclysmHUD::DrawOverheadBars(const TArray<FOverhead>& Overheads)
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, OverheadBars);
	const AActor* LocalPawn = GetOwningPawn();
	for (const FOverhead& Overhead : Overheads)
	{
		const ACataclysmCharacterBase* Character = Overhead.Character;
		if (UCataclysmCombatOverlay::DrawsNoHealthBar(Character))
		{
			continue;
		}

		float Health = 0.0f;
		float MaxHealth = 0.0f;
		if (!UCataclysmCombatOverlay::VitalsOf(Character, Health, MaxHealth))
		{
			continue;
		}

		// AND ITS SHIELD, IF IT HAS ONE. Issue #1515: a Shared Blood minion's
		// shield can be struck while its health is full.
		float Shield = 0.0f;
		float MaxShield = 0.0f;
		UCataclysmCombatOverlay::ShieldOf(Character, Shield, MaxShield);

		// AND FROM THE MOMENT IT STANDS, FOR A CREATURE A BOSS FIGHT RAISED, since the creature panel is not drawn
		// for it while the boss strip shows. See the overload.
		if (!UCataclysmCombatOverlay::ShouldShowBarFor(Health, MaxHealth,
													  Shield, MaxShield,
													  UCataclysmBossBar::RaisedByTheFight(Character)))
		{
			continue;
		}

		const FVector2D& Screen = Overhead.At;
		DrawBar(Screen.X - Px(OverheadBarWidthPx) * 0.5f, Screen.Y,
				Px(OverheadBarWidthPx), Px(OverheadBarHeightPx),
				UCataclysmCombatOverlay::BarFractionFor(Health, MaxHealth),
				UCataclysmCombatOverlay::ColourFromHex(
					UCataclysmCombatOverlay::HealthFillHexFor(Character, LocalPawn)),
				1.0f);

		// THE SHIELD ABOVE THE HEALTH, in the colour the player's own shield is
		// drawn in, the way the player's pools stack. Issue #1515.
		if (MaxShield > 0.0f)
		{
			DrawBar(Screen.X - Px(OverheadBarWidthPx) * 0.5f,
					Screen.Y - Px(OverheadBarHeightPx) - Px(BarBackingInsetPx),
					Px(OverheadBarWidthPx), Px(OverheadBarHeightPx),
					UCataclysmCombatOverlay::BarFractionFor(Shield, MaxShield),
					UCataclysmCombatOverlay::ColourFromHex(
						UCataclysmCombatOverlay::ShieldFillHex),
					1.0f);
		}
	}
}

void ACataclysmHUD::DrawRarityNames(const TArray<FOverhead>& Overheads)
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, RarityNames);

	// LOADED ONCE FOR THE WHOLE WALK. A creature fetching its own would repeat
	// the lookup for every enemy on screen, every frame, for a table that cannot
	// change while the level is loaded.
	const UDataTable* Rarities = UCataclysmEnemyRarity::LoadEnemyRarityTable();

	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(
		UCataclysmCombatOverlay::RarityNameHex);

	for (const FOverhead& Overhead : Overheads)
	{
		// ENEMIES ONLY, AND NOT EVERY CHARACTER. A minion has a bar because it has health too, and it has no rarity.
		const ACataclysmEnemyCharacter* Enemy = Cast<ACataclysmEnemyCharacter>(Overhead.Character);
		if (!Enemy)
		{
			continue;
		}

		float Health = 0.0f;
		float MaxHealth = 0.0f;
		if (!UCataclysmCombatOverlay::VitalsOf(Enemy, Health, MaxHealth))
		{
			continue;
		}

		// AND ITS STACKS OF MADNESS, which a creature of any rarity shows while it lives.
		const int32 Stacks = Health > 0.0f ? UCataclysmMadness::ReadingOf(Enemy).Stacks : 0;
		const bool bRarity = UCataclysmCombatOverlay::ShouldShowRarityNameFor(Enemy->RarityStep, Health, MaxHealth);
		if (!bRarity && Stacks <= 0)
		{
			continue;
		}

		const FString Word = UCataclysmCombatOverlay::WordsAboveTheBar(
			bRarity ? UCataclysmEnemyRarity::RarityNameForStep(Rarities, Enemy->RarityStep) : FString(), Stacks);
		if (Word.IsEmpty())
		{
			// A RUNG THE TABLE DOES NOT NAME DRAWS NOTHING, rather than an empty
			// outline over the creature's head.
			continue;
		}

		const FVector2D& Screen = Overhead.At;

		// MEASURED BEFORE IT IS DRAWN, because DrawTextCentred places the TOP of
		// the text at the height it is given, and this word has to sit above the
		// bar rather than start where the bar starts.
		const FBox2D Measured = MeasureTextCentred(
			Word, Screen.X, 0.0f, UCataclysmCombatOverlay::RarityNameScale);
		const float Height = static_cast<float>(Measured.Max.Y - Measured.Min.Y);

		DrawTextCentred(Word, Ink, Screen.X, OverheadNameTop(static_cast<float>(Screen.Y), Height, HudScale),
						UCataclysmCombatOverlay::RarityNameScale);
	}
}

void ACataclysmHUD::DrawStatusLines(const TArray<FOverhead>& Overheads)
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, StatusLines);
	const AActor* LocalPawn = GetOwningPawn();
	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(
		UCataclysmCombatOverlay::RarityNameHex);

	// ASKED TEN TIMES A SECOND AND DRAWN IN EVERY FRAME, since issue #3032, but for a stun, a knockdown and a death, which
	// have the line asked for at once: see `FCataclysmStatusLines`.
	const UWorld* World = GetWorld();
	const double Now = World ? World->GetRealTimeSeconds() : 0.0;

	// EVERY CHARACTER AND NOT ONLY A CREATURE, since issue #1515: an imp can be
	// A Second Self's chosen minion, and its line is where that is said.
	for (const FOverhead& Overhead : Overheads)
	{
		// WITH THE OWNING PAWN, since 2026-10-12: one text on the line, "Immune to you", depends on who is looking.
		const FString& Words = StatusLinesKept.LineFor(
			Overhead.Character, FCataclysmStatusLines::ShownAtOnce(Overhead.Character), Now, [&Overhead, LocalPawn]()
			{
				return UCataclysmCombatOverlay::StatusLineFor(Overhead.Character, LocalPawn);
			});
		if (Words.IsEmpty())
		{
			continue;
		}

		// THE TOP OF THE TEXT UNDER THE BOTTOM OF THE BAR AND ITS BACKING.
		DrawTextCentred(Words, Ink, Overhead.At.X, OverheadStatusTop(static_cast<float>(Overhead.At.Y), HudScale),
						UCataclysmCombatOverlay::RarityNameScale);
	}
	StatusLinesKept.KeepOnlyThoseSeenAt(Now);
}

const ACataclysmEnemyCharacter* ACataclysmHUD::CreatureUnderCursor() const
{
	const ACataclysmPlayerController* Player =
		Cast<ACataclysmPlayerController>(GetOwningPlayerController());
	if (!Player)
	{
		return nullptr;
	}

	// A CURSOR OVER AN OPEN SCREEN POINTS AT NOTHING IN THE WORLD. See the
	// header: without this a cursor resting on an inventory cell would describe
	// whatever creature happens to stand behind the panel.
	if (Player->CursorIsOverInterface())
	{
		return nullptr;
	}

	// PAWN OBJECTS RATHER THAN THE VISIBILITY CHANNEL, which is the whole trick
	// and is explained on the header. The engine's stock Pawn and CharacterMesh
	// collision profiles both set Visibility to Ignore, so a visibility trace
	// goes straight through every creature in the game.
	TArray<TEnumAsByte<EObjectTypeQuery>> Creatures;
	Creatures.Add(UEngineTypes::ConvertToObjectType(ECC_Pawn));

	FHitResult Hit;
	const bool bCapsule = Player->GetHitResultUnderCursorForObjects(
		Creatures, /*bTraceComplex=*/false, Hit);
	AActor* Under = bCapsule ? Hit.GetActor() : nullptr;

	// AND A BODY PART THAT IS NEARER THAN THAT CAPSULE. Issue #3032: the parts are in no physics scene, so the same ray
	// asks them here, only as far as the capsule it met. The player's own are asked too, because they cover the creature
	// behind them, as they always did. A minion covers it with its capsule alone.
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	FVector From;
	FVector Toward;
	UCataclysmBodyParts* Parts = UCataclysmBodyParts::In(GetWorld());
	if (Parts && Player->GetMousePosition(MouseX, MouseY)
		&& Player->DeprojectScreenPositionToWorld(MouseX, MouseY, From, Toward))
	{
		Under = Parts->NearerOf(bCapsule ? Hit : FHitResult(), From, Toward, Player->HitResultTraceDistance);
	}

	// A MINION AND THE PLAYER ARE PAWNS TOO, and neither is described here: a
	// minion has no rarity and no archetype, and the player's own health is on
	// the frame already. The cast is what excludes them.
	return Cast<ACataclysmEnemyCharacter>(Under);
}

void ACataclysmHUD::DrawCreaturePanel()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, CreaturePanel);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();

	// POINTING AT A CREATURE RESTARTS THE CLOCK, and pointing at a DIFFERENT
	// creature replaces the one being described on the same frame. So moving
	// between two enemies in a pack never shows the wrong one, and only
	// pointing at nothing leaves the last one on screen.
	if (const ACataclysmEnemyCharacter* Pointed = CreatureUnderCursor())
	{
		Described = Pointed;
		DescribedAt = Now;
	}

	// GET() RATHER THAN A RAW POINTER, because the creature may have been
	// destroyed since the cursor was on it. A weak pointer answers nullptr.
	const ACataclysmEnemyCharacter* Creature = Described.Get();
	if (!Creature)
	{
		return;
	}

	// AND IT DOES NOT GO THE MOMENT THE CURSOR DOES. See
	// UCataclysmCreaturePanel::StillDescribed for why the panel is held on
	// screen after the cursor has left the creature.
	if (!UCataclysmCreaturePanel::StillDescribed(Now - DescribedAt))
	{
		Described.Reset();
		return;
	}

	float Health = 0.0f;
	float MaxHealth = 0.0f;
	if (!UCataclysmCombatOverlay::VitalsOf(Creature, Health, MaxHealth))
	{
		return;
	}

	if (!UCataclysmCreaturePanel::ShouldShowFor(Creature, GetOwningPawn(),
											   Health, MaxHealth))
	{
		return;
	}

	// NOT FOR THE BOSS OR WHAT ITS FIGHT RAISED WHILE THE BOSS STRIP SHOWS: the strip and the bars over those
	// creatures say it. `BossBarBottomPx` is set only when `DrawBossBar` drew this frame.
	const ACataclysmEnemyCharacter* Boss = ACataclysmDungeonGameMode::CataclysmBossIn(this);
	const bool bHiddenUnderTheBossStrip = UCataclysmCreaturePanel::SuppressedBy(BossBarBottomPx >= 0.0f, Creature, Boss);

	// AND THE FIGHT LOG SAYS SO, once for each creature the panel takes up and once each time it is hidden for one, so
	// a log can show what stood under the boss strip. Added after the owner's seventh play of the Psyker, 2026-12-06.
	if (UCataclysmCreaturePanel::LogsAChange(PanelLogged.Get(), bPanelLoggedHidden, Creature, bHiddenUnderTheBossStrip))
	{
		PanelLogged = Creature;
		bPanelLoggedHidden = bHiddenUnderTheBossStrip;
		UE_LOG(LogCataclysm, Log, TEXT("%s"),
			   *UCataclysmCreaturePanel::LogLineFor(
				   UCataclysmCreaturePanel::NameOf(Creature, UCataclysmCreaturePanel::LoadEnemyArchetypeTable()), Health,
				   MaxHealth, Creature == Boss, bHiddenUnderTheBossStrip));
	}
	if (bHiddenUnderTheBossStrip)
	{
		return;
	}

	// THE WORDS FIRST, ALL OF THEM, before anything is measured. Each comes out
	// of a generated table rather than out of this file, so a creature or a rung
	// renamed in the design workbook is renamed on screen.
	const FString Title = UCataclysmCreaturePanel::TitleFor(
		UCataclysmCreaturePanel::NameOf(Creature, UCataclysmCreaturePanel::LoadEnemyArchetypeTable()),
		UCataclysmEnemyRarity::RarityNameForStep(
			UCataclysmEnemyRarity::LoadEnemyRarityTable(),
			Creature->RarityStep));

	const FString HealthText =
		UCataclysmCombatOverlay::PoolTextFor(Health, MaxHealth);

	TArray<FString> ModifierNames;
	UCataclysmCreaturePanel::ModifierNamesFor(
		UCataclysmCreaturePanel::LoadEnemyModifierTable(),
		Creature->ModifierRows, ModifierNames);

	// AND, FIRST UNDER THE HEALTH BAR, WHETHER THIS IS THE FLOOR'S COMMANDER. Issue
	// #1997. The dungeon floor rule `War_March_of_Progress` pays for killing one chosen
	// creature a floor, and this line is how a player finds out which. The lookup goes
	// through the game mode, which no automation test can reach from here; the line itself
	// comes from `LinesUnderTheHealthBar`, which a test reads.
	TArray<FString> Modifiers;
	UCataclysmCreaturePanel::LinesUnderTheHealthBar(
		ACataclysmDungeonGameMode::IsTheFloorsCommanderIn(this, Creature), ModifierNames,
		Modifiers);

	// MEASURED IN FULL BEFORE ANYTHING IS DRAWN, because the panel is as wide as
	// the widest line inside it. The X and Y passed here are throwaway: only the
	// width and height of each measurement are used, and the real positions are
	// worked out once the panel's box is known.
	const FBox2D TitleBox = MeasureTextCentred(
		Title, 0.0f, 0.0f, UCataclysmCreaturePanel::TitleScale);
	const FBox2D FiguresBox = MeasureTextCentred(
		HealthText, 0.0f, 0.0f, UCataclysmCreaturePanel::LineScale);

	const float TitleHeight = static_cast<float>(TitleBox.Max.Y - TitleBox.Min.Y);
	const float FiguresHeight =
		static_cast<float>(FiguresBox.Max.Y - FiguresBox.Min.Y);

	// THE HEALTH ROW IS AS TALL AS THE TALLER OF THE TWO THINGS IN IT. The
	// figures are drawn centred ON the bar, the way the player's own pools are
	// drawn, and the text is taller than the bar at every size this uses -- so
	// sizing the row to the bar alone would clip the figures against the
	// panel's edge.
	const float HealthRowHeight = FMath::Max(
		Px(UCataclysmCreaturePanel::HealthBarHeightPx), FiguresHeight);

	float ContentWidth = FMath::Max(
		static_cast<float>(TitleBox.Max.X - TitleBox.Min.X),
		static_cast<float>(FiguresBox.Max.X - FiguresBox.Min.X));
	float ContentHeight =
		TitleHeight + Px(UCataclysmCreaturePanel::LineGapPx) + HealthRowHeight;

	TArray<FBox2D> ModifierBoxes;
	ModifierBoxes.Reserve(Modifiers.Num());
	for (const FString& Name : Modifiers)
	{
		const FBox2D Box = MeasureTextCentred(
			Name, 0.0f, 0.0f, UCataclysmCreaturePanel::LineScale);
		ModifierBoxes.Add(Box);

		ContentWidth = FMath::Max(
			ContentWidth, static_cast<float>(Box.Max.X - Box.Min.X));
		ContentHeight += Px(UCataclysmCreaturePanel::LineGapPx)
			+ static_cast<float>(Box.Max.Y - Box.Min.Y);
	}

	const FBox2D Panel = UCataclysmCreaturePanel::PanelBoxFor(
		FVector2D(Canvas->SizeX, Canvas->SizeY), ContentWidth, ContentHeight,
		BossBarBottomPx >= 0.0f ? BossBarBottomPx + Px(UCataclysmBossBar::GapToCreaturePanelPx)
								: Px(UCataclysmCreaturePanel::TopMarginPx),
		HudScale);

	FLinearColor Fill = UCataclysmCombatOverlay::ColourFromHex(
		UCataclysmCreaturePanel::PanelHex);
	Fill.A = UCataclysmCreaturePanel::PanelOpacity;
	DrawRect(Fill, static_cast<float>(Panel.Min.X),
			 static_cast<float>(Panel.Min.Y),
			 static_cast<float>(Panel.Max.X - Panel.Min.X),
			 static_cast<float>(Panel.Max.Y - Panel.Min.Y));

	// THE EDGE, WHICH IS THE ONLY THING THAT MAKES THE PANEL A SHAPE. The fill
	// is near-black so the text stays readable, and a near-black panel over a
	// floor at the brightness the design caps a world surface at measures
	// 1.86:1 -- so on pale stone the fill alone is very nearly invisible.
	// UCataclysmCreaturePanel::EdgeHex carries the measurements.
	DrawBorder(Panel, Px(UCataclysmCreaturePanel::EdgePx),
			   UCataclysmCombatOverlay::ColourFromHex(
				   UCataclysmCreaturePanel::EdgeHex));

	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(
		UCataclysmCreaturePanel::InkHex);

	const float CentreX =
		static_cast<float>(Panel.Min.X + Panel.Max.X) * 0.5f;
	const float InnerLeft =
		static_cast<float>(Panel.Min.X) + Px(UCataclysmCreaturePanel::PaddingPx);
	const float InnerWidth = static_cast<float>(Panel.Max.X - Panel.Min.X)
		- Px(UCataclysmCreaturePanel::PaddingPx) * 2.0f;

	float Top = static_cast<float>(Panel.Min.Y)
		+ Px(UCataclysmCreaturePanel::PaddingPx);

	DrawTextCentred(Title, Ink, CentreX, Top,
					UCataclysmCreaturePanel::TitleScale);
	Top += TitleHeight + Px(UCataclysmCreaturePanel::LineGapPx);

	// THE BAR SITS IN THE MIDDLE OF ITS ROW and the figures sit in the middle of
	// the bar, so the two stay lined up whichever of them is the taller.
	const float BarTop = Top
		+ (HealthRowHeight - Px(UCataclysmCreaturePanel::HealthBarHeightPx)) * 0.5f;

	// AN OUTLINE AND A FILL RATHER THAN DrawBar, WHICH IS A TRACK AND A FILL.
	// DrawBar paints its dark backing in UCataclysmCombatOverlay::BarBackingHex,
	// which is the same near-black this panel is, so inside the panel the
	// backing would be invisible and the bar would have no visible extent at
	// all. See UCataclysmCreaturePanel::BarOutlinePx for why a lighter track
	// cannot be used instead: there is no grey that separates from both the
	// panel and the health red.
	DrawRect(UCataclysmCombatOverlay::ColourFromHex(
				 UCataclysmCombatOverlay::HealthFillHexFor(Creature, GetOwningPawn())),
			 InnerLeft, BarTop,
			 InnerWidth * UCataclysmCombatOverlay::BarFractionFor(Health,
																  MaxHealth),
			 Px(UCataclysmCreaturePanel::HealthBarHeightPx));

	DrawBorder(FBox2D(FVector2D(InnerLeft, BarTop),
					  FVector2D(InnerLeft + InnerWidth,
								BarTop + Px(UCataclysmCreaturePanel::HealthBarHeightPx))),
			   Px(UCataclysmCreaturePanel::BarOutlinePx),
			   UCataclysmCombatOverlay::ColourFromHex(
				   UCataclysmCreaturePanel::EdgeHex));

	DrawTextCentred(HealthText, Ink, CentreX,
					Top + (HealthRowHeight - FiguresHeight) * 0.5f,
					UCataclysmCreaturePanel::LineScale);
	Top += HealthRowHeight;

	// THE LINES UNDER THE BAR LAST: "this floor's Commander" when this creature is
	// it (issue #1997), then the modifiers, which are the reason this panel exists.
	// See ACataclysmCharacterBase::ModifierRows for how a creature is given
	// modifiers (issue #742).
	for (int32 Index = 0; Index < ModifierBoxes.Num(); ++Index)
	{
		Top += Px(UCataclysmCreaturePanel::LineGapPx);
		DrawTextCentred(Modifiers[Index], Ink, CentreX, Top,
						UCataclysmCreaturePanel::LineScale);
		Top += static_cast<float>(
			ModifierBoxes[Index].Max.Y - ModifierBoxes[Index].Min.Y);
	}
}

void ACataclysmHUD::DrawBossBar()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, BossBar);
	const ACataclysmEnemyCharacter* Boss = ACataclysmDungeonGameMode::CataclysmBossIn(this);
	float Health = 0.0f;
	float MaxHealth = 0.0f;
	if (!Boss || !UCataclysmCombatOverlay::VitalsOf(Boss, Health, MaxHealth)
		|| !UCataclysmBossBar::ShouldShowFor(Boss, Health, MaxHealth))
	{
		return;
	}

	// ONE LINE OF TEXT OVER ONE FULL-WIDTH BAR. The owner, 2026-12-05: the old bar and the creature panel under it
	// "Basically blocks a third of the arena from view". `UCataclysmBossBar` carries the layout and the judgement.
	// The name, then how many of the fight's creatures still stand, then as many modifier names as fit, at the left;
	// the health figures at the right.
	FString StandingCount;
	if (const ACataclysmPsykerCharacter* Psyker = Cast<ACataclysmPsykerCharacter>(Boss))
	{
		StandingCount = UCataclysmBossBar::StandingCountText(Psyker->SoulAnchorsStanding(),
			Psyker->PsychicConduitsStanding(), Psyker->SplitBodiesStanding());
	}
	// THE WAR BOSS'S GUARD, before the Death arena's branch, which a boss in any dungeon would otherwise take.
	else if (const ACataclysmWarlordCharacter* Warlord = Cast<ACataclysmWarlordCharacter>(Boss))
	{
		StandingCount = UCataclysmBossBar::StandingCountText(0, 0, 0, 0, 0, 0, Warlord->GuardHeld());
	}
	// AND THE VOID NEXUS'S COUNT DOWN TO ITS DEVOUR, before that branch for the same reason.
	else if (const ACataclysmVoidNexusCharacter* Nexus = Cast<ACataclysmVoidNexusCharacter>(Boss))
	{
		StandingCount = UCataclysmBossBar::DevourCountText(Nexus->SecondsToDevour());
	}
	// AND THE DEATH ARENA'S ACTIVE HEADSTONES AND ITS RISEN STANDING, which the game mode holds, and the Death boss's
	// Souls. Slices 2a, 2b and 3a of the Death boss.
	else if (const ACataclysmDungeonGameMode* HeadstoneMode =
				 GetWorld() ? GetWorld()->GetAuthGameMode<ACataclysmDungeonGameMode>() : nullptr)
	{
		const ACataclysmGraveGatekeeperCharacter* Grave = Cast<ACataclysmGraveGatekeeperCharacter>(Boss);
		StandingCount = UCataclysmBossBar::StandingCountText(0, 0, 0, HeadstoneMode->HeadstonesActive(),
															 HeadstoneMode->GraveRisenStanding().Num(),
															 Grave ? Grave->SoulsHeld() : 0);
	}
	// THE STACKS OF MADNESS BESIDE THE NAME, as above every other enemy's bar.
	FString Left = UCataclysmBossBar::NameLineFor(
		UCataclysmCombatOverlay::WordsAboveTheBar(
			UCataclysmCreaturePanel::NameOf(Boss, UCataclysmCreaturePanel::LoadEnemyArchetypeTable()),
			UCataclysmMadness::ReadingOf(Boss).Stacks),
		StandingCount);
	const FString Figures = UCataclysmCombatOverlay::PoolTextFor(Health, MaxHealth);

	const float Scale = UCataclysmBossBar::StripTextScale;
	const FBox2D LeftBox = MeasureTextCentred(Left, 0.0f, 0.0f, Scale);
	const FBox2D FiguresBox = MeasureTextCentred(Figures, 0.0f, 0.0f, Scale);
	const float TextHeight = static_cast<float>(FMath::Max(LeftBox.Max.Y - LeftBox.Min.Y, FiguresBox.Max.Y - FiguresBox.Min.Y));

	const FBox2D Panel = UCataclysmBossBar::BoxFor(FVector2D(Canvas->SizeX, Canvas->SizeY),
												   UCataclysmBossBar::ContentHeightFor(TextHeight, HudScale), HudScale);
	BossBarBottomPx = static_cast<float>(Panel.Max.Y);

	const float InnerLeft = static_cast<float>(Panel.Min.X) + Px(UCataclysmBossBar::PaddingPx);
	const float InnerWidth = static_cast<float>(Panel.Max.X - Panel.Min.X) - Px(UCataclysmBossBar::PaddingPx) * 2.0f;
	const float FiguresWidth = static_cast<float>(FiguresBox.Max.X - FiguresBox.Min.X);

	// THE BOSS'S MODIFIER NAMES, WHOLE OR NOT AT ALL, in what room the line has left. The creature panel used to carry
	// them and is not drawn for the boss while this shows (`UCataclysmCreaturePanel::SuppressedBy`).
	TArray<FString> ModifierNames;
	UCataclysmCreaturePanel::ModifierNamesFor(UCataclysmCreaturePanel::LoadEnemyModifierTable(), Boss->ModifierRows,
											  ModifierNames);
	if (ModifierNames.Num() > 0)
	{
		TArray<float> Widths;
		for (const FString& ModifierName : ModifierNames)
		{
			const FBox2D Box = MeasureTextCentred(ModifierName, 0.0f, 0.0f, Scale);
			Widths.Add(static_cast<float>(Box.Max.X - Box.Min.X));
		}
		const FBox2D SeparatorBox = MeasureTextCentred(UCataclysmBossBar::Separator, 0.0f, 0.0f, Scale);
		const float Room = InnerWidth - FiguresWidth - Px(UCataclysmBossBar::ItemGapPx)
			- static_cast<float>(LeftBox.Max.X - LeftBox.Min.X);
		const int32 Fit = UCataclysmBossBar::ModifiersThatFit(Widths, static_cast<float>(SeparatorBox.Max.X - SeparatorBox.Min.X), Room);
		for (int32 Index = 0; Index < Fit; ++Index)
		{
			Left += UCataclysmBossBar::Separator;
			Left += ModifierNames[Index];
		}
	}

	// THE CREATURE PANEL'S OWN PANEL, EDGE, INK AND BAR, so the two read as one game's.
	FLinearColor Fill = UCataclysmCombatOverlay::ColourFromHex(UCataclysmCreaturePanel::PanelHex);
	Fill.A = UCataclysmCreaturePanel::PanelOpacity;
	DrawRect(Fill, static_cast<float>(Panel.Min.X), static_cast<float>(Panel.Min.Y),
			 static_cast<float>(Panel.Max.X - Panel.Min.X), static_cast<float>(Panel.Max.Y - Panel.Min.Y));
	DrawBorder(Panel, Px(UCataclysmCreaturePanel::EdgePx),
			   UCataclysmCombatOverlay::ColourFromHex(UCataclysmCreaturePanel::EdgeHex));

	const FLinearColor Ink = UCataclysmCombatOverlay::ColourFromHex(UCataclysmCreaturePanel::InkHex);
	const float Top = static_cast<float>(Panel.Min.Y) + Px(UCataclysmBossBar::PaddingPx);
	DrawOutlinedText(Left, Ink, InnerLeft, Top, Scale);
	DrawOutlinedText(Figures, Ink, InnerLeft + InnerWidth - FiguresWidth, Top, Scale);

	const float BarTop = Top + TextHeight + Px(UCataclysmBossBar::LineGapPx);
	DrawRect(UCataclysmCombatOverlay::ColourFromHex(UCataclysmCombatOverlay::HealthFillHexFor(Boss, GetOwningPawn())),
			 InnerLeft, BarTop, InnerWidth * UCataclysmBossBar::FillFor(Health, MaxHealth),
			 Px(UCataclysmBossBar::BarHeightPx));
	DrawBorder(FBox2D(FVector2D(InnerLeft, BarTop), FVector2D(InnerLeft + InnerWidth, BarTop + Px(UCataclysmBossBar::BarHeightPx))),
			   Px(UCataclysmCreaturePanel::BarOutlinePx),
			   UCataclysmCombatOverlay::ColourFromHex(UCataclysmCreaturePanel::EdgeHex));

	// A MARK WHERE EACH PHASE BEGINS, standing a little above and below the bar so it reads over the fill and the
	// panel alike.
	const FLinearColor MarkInk = UCataclysmCombatOverlay::ColourFromHex(UCataclysmBossBar::MarkHex);
	for (const float Mark : UCataclysmBossBar::MarksFor(Boss->PhaseHealthFractions))
	{
		const float X = UCataclysmBossBar::MarkXFor(InnerLeft, InnerWidth, Mark);
		DrawRect(MarkInk, X - Px(UCataclysmBossBar::MarkWidthPx) * 0.5f, BarTop - Px(UCataclysmBossBar::MarkOverhangPx),
				 Px(UCataclysmBossBar::MarkWidthPx), Px(UCataclysmBossBar::BarHeightPx) + Px(UCataclysmBossBar::MarkOverhangPx) * 2.0f);
	}
}

void ACataclysmHUD::DrawDropNames()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, DropNames);
	UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	// REBUILT EVERY FRAME, because a name that was not drawn this frame is not
	// clickable this frame. A drop behind the camera, or one just picked up, has
	// to leave this list or a click at its old position would still find it.
	DropNameRects.Reset();
	DropsNamed.Reset();

	// WHERE THE CHARACTER IS STANDING, because since issue #1116 a name is only
	// drawn for a drop within ten metres of them.
	//
	// NOBODY TO MEASURE FROM DRAWS NOTHING, and it draws nothing AFTER the two
	// lists have been emptied. Returning before that would leave last frame's
	// rectangles in place and a click would still find drops through them.
	const APawn* LocalPawn = GetOwningPawn();
	if (!LocalPawn)
	{
		return;
	}

	// WHICH DROPS ARE NEAR ENOUGH TO NAME IS DECIDED OUTSIDE THIS DRAW CALL, by
	// UCataclysmDropPickup::DropsToName, which is where it can be tested with
	// real drops at real distances. Nothing inside DrawHUD can be: AHUD checks
	// FApp::CanEverRender() first and the automation command passes -nullrhi.
	//
	// ASKED FOR EACH FRAME rather than kept as a list here. A drop appears when
	// something dies and goes away when it is picked up, and neither of those
	// happens through this class; keeping a copy would be a second record of
	// what is on the floor and a way for the two to disagree.
	TArray<ACataclysmDroppedItem*> InRange;
	UCataclysmDropPickup::DropsToName(World, LocalPawn->GetActorLocation(),
									  InRange);

	// THE LOOT FILTER DECIDES WHICH OF THOSE ARE NAMED AND HOW. Issue #2846, slice LF1. A drop it hides gets no tag,
	// so no click and no hover finds it, unless the reveal key (Alt) is held; then it is drawn faintly and is as
	// clickable as any other (the owner's ruling O3). Read every frame, against what the character wears now, so a
	// change of gear or of filter shows on the next frame.
	const ACataclysmPlayerController* Controller = Cast<ACataclysmPlayerController>(GetOwningPlayerController());
	const bool bReveal = Controller != nullptr && Controller->IsRevealingHiddenDrops();
	TArray<ACataclysmDroppedItem*> Nearby;
	TArray<FCataclysmLootVerdict> Verdicts;
	UCataclysmLootFilterRules::VisibleDrops(InRange, UCataclysmGameInstance::ActiveLootFilterIn(this),
									   UCataclysmLootFilterRules::ContextOf(LocalPawn), bReveal,
									   UCataclysmItemModifiers::LoadBaseTable(), Nearby, Verdicts);
	TArray<FCataclysmLootVerdict> VerdictsNamed;
	const UDataTable* Rarities = UCataclysmDropRoll::LoadGearRarityTable();

	// MEASURED FIRST AND DRAWN AFTERWARDS, in two passes over the same list,
	// because where a name goes depends on where the other names went. Drawing
	// as they were found would print the first one before it was known that the
	// third would land on top of it.
	for (int32 Found = 0; Found < Nearby.Num(); ++Found)
	{
		ACataclysmDroppedItem* Drop = Nearby[Found];
		const FCataclysmLootVerdict& Verdict = Verdicts[Found];
		const FVector Anchor = Drop->GetActorLocation()
			+ FVector(0.0f, 0.0f, ACataclysmDroppedItem::NameHeightCm);

		// THE Z TEST IS WHAT REJECTS ANYTHING BEHIND THE CAMERA, the same test
		// and the same reasoning as DrawOverheadBars above.
		const FVector Screen = Project(Anchor, /*bClampToZeroPlane=*/false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		// THE WHOLE TAG IS RECORDED, NOT JUST THE TEXT. TagAround grows the
		// text by its padding and its rarity's border thickness, so a
		// Cataclysmic tag is 11 pixels bigger on every side than its letters.
		// Recording only the text would let two tags print over each other
		// while their texts did not, and would leave a click on the border
		// finding nothing.
		//
		// THE TWO ARRAYS ARE APPENDED TOGETHER AND NOWHERE ELSE, which is what
		// keeps index N of one describing the same drop as index N of the other.
		const FBox2D Text = MeasureTextCentred(Drop->DisplayName, Screen.X,
											   Screen.Y, Verdict.Scale);
		DropNameRects.Add(UCataclysmDropPickup::TagAround(
			Text, UCataclysmDropPickup::NameBorderThicknessOf(*Drop)));
		DropsNamed.Add(Drop);
		VerdictsNamed.Add(Verdict);
	}

	// NOTHING IS DRAWN YET, so a tag that would have sat on top of another can
	// still be moved. The rectangles that move are the same ones a click is
	// tested against, so a name stays clickable wherever it ends up.
	UCataclysmDropPickup::SeparateOverlappingNames(
		DropNameRects, UCataclysmDropPickup::NameGapPx);

	for (int32 Index = 0; Index < DropNameRects.Num(); ++Index)
	{
		const ACataclysmDroppedItem* Drop = DropsNamed[Index].Get();
		if (!Drop)
		{
			continue;
		}

		const FBox2D& Tag = DropNameRects[Index];
		const FCataclysmLootVerdict& Verdict = VerdictsNamed[Index];
		const int32 Thickness =
			UCataclysmDropPickup::NameBorderThicknessOf(*Drop);

		// A HIDDEN DROP SHOWN BY THE REVEAL KEY IS DRAWN FAINTLY, so it reads as one the filter hides.
		const float Alpha = Verdict.bHidden ? UCataclysmLootFilterRules::RevealedAlpha : 1.0f;
		FLinearColor Border = Drop->NameColour;
		Border.A *= Alpha;
		FLinearColor Letters = Verdict.TextColour != INDEX_NONE
			? UCataclysmLootFilterRules::PaletteColour(Verdict.TextColour, Rarities)
			: Drop->NameColour;
		Letters.A *= Alpha;

		// A RESTYLE'S BACKGROUND fills the tag inside its border, drawn first so the border and letters sit on it.
		if (Verdict.BackgroundColour != INDEX_NONE)
		{
			FLinearColor Fill = UCataclysmLootFilterRules::PaletteColour(Verdict.BackgroundColour, Rarities);
			Fill.A *= Alpha;
			DrawRect(Fill, static_cast<float>(Tag.Min.X), static_cast<float>(Tag.Min.Y),
					 static_cast<float>(Tag.Max.X - Tag.Min.X), static_cast<float>(Tag.Max.Y - Tag.Min.Y));
		}

		// THE BORDER IS THE SECOND CHANNEL, and it is drawn before the text so
		// the letters sit on top of it rather than under it. IT KEEPS THE RARITY'S
		// COLOUR AND WIDTH under any restyle: the owner's ruling O2 of 2026-11-22
		// keeps the border the rarity marker (#718).
		DrawBorder(Tag, static_cast<float>(Thickness), Border);

		// THE TEXT SITS INSIDE THE BORDER AND ITS PADDING. TagAround grew the
		// text by exactly this much on every side, so undoing it here puts the
		// letters back where they were measured.
		const float Inset = static_cast<float>(
			UCataclysmDropPickup::NameBorderPaddingPx + Thickness);
		DrawOutlinedText(Drop->DisplayName, Letters,
						 Tag.Min.X + Inset, Tag.Min.Y + Inset, Verdict.Scale);
	}
}

void ACataclysmHUD::DrawBorder(const FBox2D& Around, float Thickness,
							   const FLinearColor& Colour)
{
	if (!Around.bIsValid || Thickness <= 0.0f)
	{
		return;
	}

	// A BLACK BAND ONE PIXEL WIDER ON EACH SIDE, DRAWN FIRST. See the header for
	// why the border needs its own contrast rather than relying on the floor.
	FLinearColor Edge = FLinearColor::Black;
	Edge.A = Colour.A;

	const auto Hollow = [this](const FBox2D& Box, float Deep,
							   const FLinearColor& Paint)
	{
		const float Width = static_cast<float>(Box.Max.X - Box.Min.X);
		const float Height = static_cast<float>(Box.Max.Y - Box.Min.Y);
		const float Left = static_cast<float>(Box.Min.X);
		const float Top = static_cast<float>(Box.Min.Y);

		DrawRect(Paint, Left, Top, Width, Deep);
		DrawRect(Paint, Left, Top + Height - Deep, Width, Deep);
		DrawRect(Paint, Left, Top, Deep, Height);
		DrawRect(Paint, Left + Width - Deep, Top, Deep, Height);
	};

	Hollow(FBox2D(Around.Min - FVector2D(1.0, 1.0),
				  Around.Max + FVector2D(1.0, 1.0)), Thickness + 2.0f, Edge);
	Hollow(Around, Thickness, Colour);
}

void ACataclysmHUD::DrawFloorObjectNames()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, FloorObjectNames);
	// REBUILT EVERY FRAME, for the reason the drops' names are: a tag not drawn this frame is not clickable this frame.
	ObjectNameRects.Reset();
	ObjectsNamed.Reset();

	UWorld* World = GetWorld();
	const APawn* LocalPawn = GetOwningPawn();
	if (!World || !LocalPawn)
	{
		return;
	}

	// AS FAR AS A DROP'S NAME IS SHOWN, so a floor object is named from as far off as a drop is.
	TArray<ACataclysmFloorObject*> Nearby;
	ACataclysmFloorObject::ObjectsToName(World, LocalPawn->GetActorLocation(), UCataclysmDropPickup::NameShownRangeCm,
										 Nearby);

	// A PLAIN BORDER, the thinnest a drop's name has: an object has no rarity to show.
	constexpr int32 BorderPx = 1;
	for (ACataclysmFloorObject* Object : Nearby)
	{
		const FVector Screen = Project(
			Object->GetActorLocation() + FVector(0.0f, 0.0f, Object->NameHeight()),
			/*bClampToZeroPlane=*/false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}
		const FBox2D Text = MeasureTextCentred(Object->DisplayName, Screen.X, Screen.Y, 1.0f);
		ObjectNameRects.Add(UCataclysmDropPickup::TagAround(Text, BorderPx));
		ObjectsNamed.Add(Object);
	}

	UCataclysmDropPickup::SeparateOverlappingNames(ObjectNameRects, UCataclysmDropPickup::NameGapPx);

	for (int32 Index = 0; Index < ObjectNameRects.Num(); ++Index)
	{
		const ACataclysmFloorObject* Object = ObjectsNamed[Index].Get();
		if (!Object)
		{
			continue;
		}
		const FBox2D& Tag = ObjectNameRects[Index];
		DrawBorder(Tag, static_cast<float>(BorderPx), Object->NameColour);
		const float Inset = static_cast<float>(UCataclysmDropPickup::NameBorderPaddingPx + BorderPx);
		DrawOutlinedText(Object->DisplayName, Object->NameColour, Tag.Min.X + Inset, Tag.Min.Y + Inset, 1.0f);
	}
}

void ACataclysmHUD::DrawReaperSoulNames()
{
	UWorld* World = GetWorld();
	const APawn* LocalPawn = GetOwningPawn();
	if (!World || !LocalPawn)
	{
		return;
	}

	// AS FAR AS A DROP'S NAME IS SHOWN, and every Soul there, whosever it is: a Soul is a thing on the floor, as a drop
	// is, and the tag says nothing about who may take it.
	TArray<ACataclysmReaperSoul*> Nearby;
	ACataclysmReaperSoul::SoulsToName(World, LocalPawn->GetActorLocation(), UCataclysmDropPickup::NameShownRangeCm,
									  Nearby);
	TArray<FVector> Over;
	for (const ACataclysmReaperSoul* Soul : Nearby)
	{
		Over.Add(Soul->GetActorLocation());
	}
	DrawPlainTags(Over, ACataclysmReaperSoul::NameHeightCm, FString(ACataclysmReaperSoul::NameText),
				  ACataclysmReaperSoul::NameColour());
}

void ACataclysmHUD::DrawRemainsNames()
{
	UWorld* World = GetWorld();
	const APawn* LocalPawn = GetOwningPawn();
	if (!World || !LocalPawn)
	{
		return;
	}

	// AS FAR AS A DROP'S NAME IS SHOWN, and only the viewer's own: "which only you see".
	TArray<ACataclysmRemainsMarker*> Nearby;
	UCataclysmRemains::RemainsToName(LocalPawn, LocalPawn->GetActorLocation(), UCataclysmDropPickup::NameShownRangeCm,
									 Nearby);
	TArray<FVector> Over;
	TArray<FString> Words;
	for (const ACataclysmRemainsMarker* Remains : Nearby)
	{
		Over.Add(Remains->GetActorLocation());
		Words.Add(UCataclysmRemains::TagOf(LocalPawn, Remains));
	}
	DrawPlainTags(Over, ACataclysmRemainsMarker::NameHeightCm, Words, ACataclysmRemainsMarker::NameColour());
}

void ACataclysmHUD::DrawHarvestedSoulNames()
{
	UWorld* World = GetWorld();
	const APawn* LocalPawn = GetOwningPawn();
	if (!World || !LocalPawn)
	{
		return;
	}

	// AS FAR AS A DROP'S NAME IS SHOWN, as a Reaper's Soul's is. Issue #1671.
	TArray<ACataclysmHarvestedSoul*> Floating;
	ACataclysmHarvestedSoul::FloatingIn(World, nullptr, Floating);
	const FVector Standing = LocalPawn->GetActorLocation();
	TArray<FVector> Over;
	for (const ACataclysmHarvestedSoul* Soul : Floating)
	{
		if (FVector::Dist2D(Soul->GetActorLocation(), Standing) <= UCataclysmDropPickup::NameShownRangeCm)
		{
			Over.Add(Soul->GetActorLocation());
		}
	}
	DrawPlainTags(Over, ACataclysmHarvestedSoul::NameHeightCm, FString(ACataclysmHarvestedSoul::NameText),
				  ACataclysmHarvestedSoul::NameColour());
}

void ACataclysmHUD::DrawSoulShardNames()
{
	UWorld* World = GetWorld();
	const APawn* LocalPawn = GetOwningPawn();
	if (!World || !LocalPawn)
	{
		return;
	}
	// AS FAR AS A DROP'S NAME IS SHOWN, as a Harvested Soul's is. Slice 3b of the Death boss.
	TArray<ACataclysmGraveSoulShard*> Shards;
	ACataclysmGraveSoulShard::ShardsIn(World, nullptr, Shards);
	const FVector Standing = LocalPawn->GetActorLocation();
	TArray<FVector> Over;
	for (const ACataclysmGraveSoulShard* Shard : Shards)
	{
		if (FVector::Dist2D(Shard->GetActorLocation(), Standing) <= UCataclysmDropPickup::NameShownRangeCm)
		{
			Over.Add(Shard->GetActorLocation());
		}
	}
	DrawPlainTags(Over, ACataclysmGraveSoulShard::NameHeightCm, FString(ACataclysmGraveSoulShard::NameText),
				  ACataclysmGraveSoulShard::NameColour());
}

void ACataclysmHUD::DrawPlainTags(const TArray<FVector>& Over, float HeightCm, const FString& Words,
								  const FLinearColor& Ink)
{
	TArray<FString> ForEach;
	ForEach.Init(Words, Over.Num());
	DrawPlainTags(Over, HeightCm, ForEach, Ink);
}

void ACataclysmHUD::DrawPlainTags(const TArray<FVector>& Over, float HeightCm, const TArray<FString>& Words,
								  const FLinearColor& Ink)
{
	// A PLAIN BORDER, as a floor object's: a soul has no rarity to show, and remains say theirs in words. Measured first and
	// drawn after, so two souls together do not print over each other.
	constexpr int32 BorderPx = 1;
	TArray<FBox2D> Boxes;
	TArray<FString> Shown;
	for (int32 Index = 0; Index < Over.Num() && Index < Words.Num(); ++Index)
	{
		const FVector Screen = Project(Over[Index] + FVector(0.0f, 0.0f, HeightCm), /*bClampToZeroPlane=*/false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}
		Boxes.Add(UCataclysmDropPickup::TagAround(MeasureTextCentred(Words[Index], Screen.X, Screen.Y, 1.0f), BorderPx));
		Shown.Add(Words[Index]);
	}

	UCataclysmDropPickup::SeparateOverlappingNames(Boxes, UCataclysmDropPickup::NameGapPx);

	const float Inset = static_cast<float>(UCataclysmDropPickup::NameBorderPaddingPx + BorderPx);
	for (int32 Index = 0; Index < Boxes.Num(); ++Index)
	{
		const FBox2D& Tag = Boxes[Index];
		DrawBorder(Tag, static_cast<float>(BorderPx), Ink);
		DrawOutlinedText(Shown[Index], Ink, Tag.Min.X + Inset, Tag.Min.Y + Inset, 1.0f);
	}
}

ACataclysmFloorObject* ACataclysmHUD::FloorObjectUnderPoint(const FVector2D& Point) const
{
	const int32 Index = UCataclysmDropPickup::IndexOfNameUnderPoint(ObjectNameRects, Point);
	if (Index == INDEX_NONE || !ObjectsNamed.IsValidIndex(Index))
	{
		return nullptr;
	}
	return ObjectsNamed[Index].Get();
}

ACataclysmDroppedItem* ACataclysmHUD::DropUnderPoint(const FVector2D& Point) const
{
	const int32 Index =
		UCataclysmDropPickup::IndexOfNameUnderPoint(DropNameRects, Point);
	if (Index == INDEX_NONE || !DropsNamed.IsValidIndex(Index))
	{
		return nullptr;
	}

	// GET() RATHER THAN A RAW POINTER, because the drop may have been destroyed
	// since it was drawn. A weak pointer answers nullptr; a raw one would not.
	return DropsNamed[Index].Get();
}

void ACataclysmHUD::DrawDamageNumbers()
{
	CSV_SCOPED_TIMING_STAT(CataclysmHud, DamageNumbers);
	const UWorld* World = GetWorld();
	if (!World)
	{
		return;
	}

	const float Now = World->GetTimeSeconds();

	for (const FCataclysmDamageNumber& Number : Numbers)
	{
		const float Age = Now - Number.StartedAt;
		const float Opacity = UCataclysmCombatOverlay::FadeFor(Age);
		if (Opacity <= 0.0f)
		{
			continue;
		}

		const FVector Screen =
			Project(Number.WorldAnchor, /*bClampToZeroPlane=*/false);
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		// IT RISES IN SCREEN PIXELS RATHER THAN IN CENTIMETRES. A world-space
		// rise looks different depending on how far away the blow landed and how
		// far the camera is zoomed out, and the mouse wheel zooms this camera.
		// A pixel rise looks the same everywhere, which is what makes several
		// numbers at different distances readable at once.
		const float Top = Screen.Y - Px(UCataclysmCombatOverlay::RisePixelsFor(Age));

		FLinearColor Colour = Number.Colour;
		Colour.A = Opacity;

		DrawTextCentred(Number.Text, Colour, Screen.X, Top, Number.Scale);
	}
}
