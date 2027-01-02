// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmEmpireStatusBar.h"

#include "Empire/CataclysmEmpireMap.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmSurge.h"
#include "HAL/IConsoleManager.h"
#include "Interface/CataclysmCreaturePanel.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Player/CataclysmGameInstance.h"

// Warm near-white, as six-digit sRGB hex for the reason `CataclysmCombatOverlay.cpp` gives. The rarity word's ink.
const TCHAR* UCataclysmEmpireStatusBar::TextHex = TEXT("F5F0EA");

namespace
{
	/**
	 * Whether the empire status bar is drawn.
	 *
	 * ITS OWN SWITCH, beside the overlay's, so a player recording a fight can take it off without losing the bars or
	 * the numbers, and the other way round.
	 */
	TAutoConsoleVariable<int32> CVarShowEmpireStatusBar(
		TEXT("Cataclysm.Overlay.EmpireStatusBar"),
		1,
		TEXT("Whether the empire status bar -- dungeons standing, the next surge, cities at risk -- is drawn in the top "
			 "left corner. 1 draws it, 0 does not. Nothing is drawn while no empire run is bound, whatever this is set "
			 "to."),
		ECVF_Default);
}

bool FCataclysmEmpireStatusFacts::HasTheSameFiguresAs(const FCataclysmEmpireStatusFacts& Other) const
{
	// EVERY FIELD, so a figure that moved is never drawn stale. A new field goes here as well.
	return bRunBound == Other.bRunBound
		&& DungeonsStanding == Other.DungeonsStanding
		&& QuestDungeonsStanding == Other.QuestDungeonsStanding
		&& DaysToNextSurge == Other.DaysToNextSurge
		&& DaysOwed == Other.DaysOwed
		&& CitiesAtRisk == Other.CitiesAtRisk;
}

bool UCataclysmEmpireStatusBar::Enabled()
{
	return CVarShowEmpireStatusBar.GetValueOnAnyThread() != 0;
}

// ---------------------------------------------------------------------------
// Gathering the figures from a run
// ---------------------------------------------------------------------------

int32 UCataclysmEmpireStatusBar::CitiesAtRiskIn(const UCataclysmEmpireRun* Run)
{
	if (Run == nullptr || Run->Map == nullptr)
	{
		return 0;
	}

	// A SET, SO A CITY CARRYING SEVERAL DUNGEONS COUNTS ONCE. Ruling (a): the bar counts cities, and three dungeons on
	// one Outpost put one city at risk.
	//
	// HELD INLINE, because the HUD asks this every frame: the map has 25 cities (`UCataclysmEmpireMap::Radius` 3), so
	// thirty-two places never reach the heap.
	TSet<int32, DefaultKeyFuncs<int32>, TInlineSetAllocator<32>> AtRisk;

	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		// A FALLEN CITY HAS NOTHING LEFT TO LOSE, though a Fallen City dungeon stands on it from the day it falls.
		const FCataclysmCity* City = Run->Map->Find(Dungeon.CityId);
		if (City != nullptr && !City->bFallen)
		{
			AtRisk.Add(Dungeon.CityId);
		}
	}

	return AtRisk.Num();
}

int32 UCataclysmEmpireStatusBar::DaysToNextSurgeIn(const UCataclysmEmpireRun* Run)
{
	if (Run == nullptr || Run->Surges == nullptr)
	{
		return 0;
	}

	// FROM THE DAY THE WALK HAS REACHED, ruling (b). The day the run shows does not move during a walk -- its days are
	// owed and run when the player leaves -- so counting from `Day()` alone would hold the countdown still while the
	// player walks floor after floor towards the surge.
	const float Days = Run->Surges->DaysUntilNextSurge(Run->Day() + Run->DaysOwed());

	// ROUNDED UP: a surge 10.5 days off lands on the eleventh day, the first whole day at or after it.
	return FMath::Max(0, FMath::CeilToInt(Days));
}

FCataclysmEmpireStatusFacts UCataclysmEmpireStatusBar::FactsOf(const UCataclysmEmpireRun* Run)
{
	FCataclysmEmpireStatusFacts Facts;

	// A RUN THAT HAS NOT BEGUN IS NOT A RUN TO SHOW. `Begin` is what builds the map, the clock and the scheduler, so a
	// run object without them is the same case as no run, as `UCataclysmEmpireMapLayout::ProgressLine` treats it.
	if (Run == nullptr || Run->Map == nullptr || Run->Clock == nullptr || Run->Surges == nullptr)
	{
		return Facts;
	}

	Facts.bRunBound = true;

	// THE CATACLYSM BOSS DUNGEON IS ONE OF THEM once the run has opened it: it stands, on no city, so "4 dungeons
	// standing" is still true with it in the four. It puts no city at risk -- `CitiesAtRiskIn` finds no city for it --
	// which is also true: it never bites one. Read again for issue #1324 slice 6c (2026-11-03) and left as it was;
	// `Cataclysm.BossOnTheMap.TheStatusBarCountsTheBossAsStandingAndPutsNoCityAtRisk` holds both.
	Facts.DungeonsStanding = Run->DungeonCount();
	Facts.QuestDungeonsStanding = UCataclysmEmpireMapLayout::QuestDungeonsStanding(Run);
	Facts.DaysToNextSurge = DaysToNextSurgeIn(Run);
	Facts.DaysOwed = Run->DaysOwed();
	Facts.CitiesAtRisk = CitiesAtRiskIn(Run);
	return Facts;
}

FCataclysmEmpireStatusFacts UCataclysmEmpireStatusBar::FactsForWorld(const UObject* WorldContext)
{
	// NEVER STARTING ONE. A player pressing Play in `L_Dungeon` to look at a floor is not beginning a campaign, for the
	// reason `ACataclysmDungeonGameMode::EmpireRun` gives.
	return FactsOf(UCataclysmGameInstance::EmpireRunFor(WorldContext, /*bStartIfNone*/ false));
}

// ---------------------------------------------------------------------------
// What the line says
// ---------------------------------------------------------------------------

FString UCataclysmEmpireStatusBar::LineFor(const FCataclysmEmpireStatusFacts& Facts)
{
	if (!Facts.bRunBound)
	{
		return FString();
	}

	// THE EMPIRE MAP'S OWN WORDS, so the two cannot drift. Issue #2800, ruled 2026-11-21.
	const FString Dungeons =
		UCataclysmEmpireMapLayout::StandingWords(Facts.DungeonsStanding, Facts.QuestDungeonsStanding);

	FString Surge;
	if (Facts.DaysToNextSurge <= 0 && Facts.DaysOwed > 0)
	{
		// THE DAYS OWED REACH IT, and they run when the player leaves.
		Surge = TEXT("surge when you leave");
	}
	else if (Facts.DaysToNextSurge <= 1)
	{
		// ONE DAY OFF, OR ALREADY DUE WITH NOTHING OWED: either way it lands as the next day begins.
		Surge = TEXT("surge tomorrow");
	}
	else
	{
		Surge = TEXT("surge in ") + UCataclysmEmpireMapLayout::DaysShown(static_cast<float>(Facts.DaysToNextSurge));
	}

	const FString Cities = FString::Printf(TEXT("%d %s at risk"), Facts.CitiesAtRisk,
										   Facts.CitiesAtRisk == 1 ? TEXT("city") : TEXT("cities"));

	return FString::Printf(TEXT("%s | %s | %s"), *Dungeons, *Surge, *Cities);
}

FString UCataclysmEmpireStatusBar::LineForWorld(const UObject* WorldContext)
{
	return LineFor(FactsForWorld(WorldContext));
}

// ---------------------------------------------------------------------------
// Where it goes
// ---------------------------------------------------------------------------

float UCataclysmEmpireStatusBar::RoomBesideThePanel(float ViewportWidth, float Scale)
{
	const float PanelLeft = ViewportWidth * (1.0f - UCataclysmCreaturePanel::MinimumWidthShare) * 0.5f;
	return PanelLeft - (GapToPanelPx + LeftPx) * Scale;
}

float UCataclysmEmpireStatusBar::ScaleToFit(float WidthAtBaseScale, float ViewportWidth, float Scale)
{
	if (WidthAtBaseScale <= 0.0f)
	{
		return BaseScale;
	}

	const float Room = RoomBesideThePanel(ViewportWidth, Scale);
	if (Room <= 0.0f)
	{
		return SmallestScale;
	}

	// TEXT WIDTH IS LINEAR IN ITS SCALE, so the scale that fits is the base scale times the share of the line that fits.
	return FMath::Clamp(BaseScale * Room / WidthAtBaseScale, SmallestScale, BaseScale);
}
