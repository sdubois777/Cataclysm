// Copyright Stephen Dubois. All Rights Reserved.

#include "Interface/CataclysmEmpireMapLayout.h"

#include "DayClock/CataclysmDayClock.h"
#include "Empire/CataclysmEmpireRun.h"
#include "Empire/CataclysmRoster.h"
#include "Empire/CataclysmSurge.h"
#include "Interface/CataclysmCityScreenLayout.h"
#include "Interface/CataclysmWalkFromTheScreen.h"
#include "Items/CataclysmDropRoll.h"
#include "Items/CataclysmDroppedItem.h"
#include "Items/CataclysmHoard.h"
#include "Items/CataclysmWearing.h"
#include "Character/CataclysmEnemyCharacter.h"
#include "GameFramework/PlayerController.h"
#include "Engine/World.h"
#include "Character/CataclysmGraveGatekeeperCharacter.h"
#include "Character/CataclysmPlayerCharacter.h"
#include "Character/CataclysmWarlordCharacter.h"
#include "Dungeon/CataclysmArenaBossStrength.h"
#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Dungeon/CataclysmEnemyScore.h"
#include "Dungeon/CataclysmGraveyardHeadstones.h"
#include "Dungeon/CataclysmPowerGapRewards.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Save/CataclysmSaveRecords.h"

int32 UCataclysmEmpireMapLayout::CellsAcross()
{
	// DERIVED FROM THE MAP'S OWN RADIUS AND NOT WRITTEN DOWN AGAIN. The lattice
	// runs from -3 to 3 on each axis, so it is seven cells across; a radius that
	// ever changed would change the drawing with it rather than leaving a stale
	// seven here.
	return 2 * UCataclysmEmpireMap::Radius + 1;
}

FVector2D UCataclysmEmpireMapLayout::DiamondSize()
{
	// THE CENTRES SPAN SIX CELLS, NOT SEVEN, and then half a city hangs off each
	// end. Measuring it as seven cells would be close enough to look right and
	// would leave the diamond slightly smaller than the panel it was fitted to,
	// which is a margin nobody asked for.
	const float Cells = static_cast<float>(CellsAcross() - 1);

	return FVector2D(Cells * CellWidthPx + CityWidthPx,
					 Cells * CellHeightPx + CityHeightPx);
}

float UCataclysmEmpireMapLayout::ScaleToFit(FVector2D PanelSize)
{
	const FVector2D Diamond = DiamondSize();
	if (Diamond.X <= 0.0 || Diamond.Y <= 0.0)
	{
		return SmallestScale;
	}

	const double Room = 2.0 * FitMarginPx;
	const double Wide = PanelSize.X - Room;
	const double Tall = PanelSize.Y - Room;

	if (Wide <= 0.0 || Tall <= 0.0)
	{
		// A PANEL SMALLER THAN ITS OWN MARGINS. It happens while a screen is
		// being laid out and before Slate has given it a size, and the smallest
		// scale is a poor drawing rather than a division by nothing.
		return SmallestScale;
	}

	return ClampScale(static_cast<float>(
		FMath::Min(Wide / Diamond.X, Tall / Diamond.Y)));
}

FVector2D UCataclysmEmpireMapLayout::PositionFor(int32 R, int32 C, float Scale,
												 FVector2D PanelSize)
{
	// ACROSS, THE PANEL'S MIDDLE. DOWN, FROM ITS TOP EDGE, since 2027-01-01: the line under the map lists a city's dungeons one below
	// another, and the panel gets the room that line leaves. Placed by the middle, the map moved under the cursor each time the list
	// grew or shrank. In a panel the diamond just fits, both are the same place.
	const FVector2D Centre(PanelSize.X * 0.5, FitMarginPx + DiamondSize().Y * Scale * 0.5);

	// THE ROW GROWS DOWNWARDS AND THE COLUMN RIGHTWARDS, which is what turns the
	// taxicab ball into the diamond the design document draws: the Pillar at
	// (0,0) lands in the middle, and a cell at (-3,0) lands three rows above it.
	return Centre + FVector2D(C * CellWidthPx * Scale, R * CellHeightPx * Scale);
}

FVector2D UCataclysmEmpireMapLayout::CitySize(float Scale)
{
	return FVector2D(CityWidthPx * Scale, CityHeightPx * Scale);
}

float UCataclysmEmpireMapLayout::ClampScale(float Scale)
{
	return FMath::Clamp(Scale, SmallestScale, LargestScale);
}

ECataclysmCityMark UCataclysmEmpireMapLayout::MarkFor(
	const UCataclysmEmpireMap* Map, int32 CityId)
{
	if (Map == nullptr)
	{
		return ECataclysmCityMark::Sealed;
	}

	const FCataclysmCity* City = Map->Find(CityId);
	if (City == nullptr)
	{
		return ECataclysmCityMark::Sealed;
	}

	if (City->bFallen)
	{
		return ECataclysmCityMark::Fallen;
	}

	// THE MAP'S OWN ANSWER. `IsExposed` is what decides where a surge can land,
	// so asking anything else here would show the player a rule the game does
	// not obey.
	return Map->IsExposed(CityId) ? ECataclysmCityMark::Exposed
								  : ECataclysmCityMark::Sealed;
}

FString UCataclysmEmpireMapLayout::CityLabel(const UCataclysmEmpireMap* Map,
											 int32 CityId)
{
	if (Map == nullptr)
	{
		return FString();
	}

	const FCataclysmCity* City = Map->Find(CityId);
	if (City == nullptr)
	{
		return FString();
	}

	const FString Tier = UCataclysmEmpireMap::TierName(City->Tier);

	if (City->bFallen)
	{
		// AN ERASED CITY IS NOT A LOST ONE: a lost one can be retaken.
		return City->bErased ? FString::Printf(TEXT("%s erased"), *Tier) : FString::Printf(TEXT("%s lost"), *Tier);
	}

	// ROUNDED UP, SO A CITY WITH ANYTHING LEFT NEVER READS AS 0%. A player told
	// a city is at nothing would stop defending it, and a city at 0.4% is still
	// standing and still savable.
	//
	// OF THE MAXIMUM WITH THE EMPIRE UPGRADE TREE. Issue #2741 slice 3a. A point bought mid-run keeps the share, since
	// issue #2859: an Outpost at 80% reads 80% after a point of Foundation, at 840 of 1050.
	const int32 Percent = FMath::CeilToInt(Map->DefenceFractionOf(*City) * 100.0f);

	return FString::Printf(TEXT("%s %d%%"), *Tier, FMath::Clamp(Percent, 0, 100));
}

bool UCataclysmEmpireMapLayout::CityOpensItsScreen(const UCataclysmEmpireMap* Map, int32 CityId)
{
	// EVERY CITY, A FALLEN ONE INCLUDED: its screen lists the Fallen City dungeon standing on it, with the Walk that
	// retakes it, and an erased one's says it can never be retaken. Issue #2866.
	return Map != nullptr && Map->Find(CityId) != nullptr;
}

bool UCataclysmEmpireMapLayout::IsCityDimmed(const UCataclysmEmpireMap* Map, int32 CityId)
{
	return MarkFor(Map, CityId) == ECataclysmCityMark::Fallen;
}

int32 UCataclysmEmpireMapLayout::FallenCityDungeonOn(const UCataclysmEmpireRun* Run, int32 CityId)
{
	if (Run == nullptr)
	{
		return INDEX_NONE;
	}

	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.CityId == CityId && Dungeon.Type == ECataclysmDungeonType::FallenCity)
		{
			return Dungeon.DungeonId;
		}
	}

	return INDEX_NONE;
}

FString UCataclysmEmpireMapLayout::FallenCityDetail(const UCataclysmEmpireRun* Run, int32 CityId)
{
	const FCataclysmCity* City = Run != nullptr && Run->Map != nullptr ? Run->Map->Find(CityId) : nullptr;
	if (City == nullptr || !City->bFallen)
	{
		return FString();
	}

	// AN ERASED CITY LEAVES NO FALLEN CITY DUNGEON (`UCataclysmEmpireRun::AddFallenCityDungeon`), and `Retake` refuses it.
	if (City->bErased)
	{
		return FString::Printf(TEXT("erased by the Void with %d Void stacks, it can never be retaken"), VoidStacksShown(*City));
	}

	// HOW IT COMES BACK, while the dungeon that brings it back stands on it. Issue #2866.
	return FallenCityDungeonOn(Run, CityId) != INDEX_NONE
		? FString(TEXT("fallen: walk its Fallen City dungeon to retake it (press the city, then Walk)"))
		: FString(TEXT("fallen"));
}

FString UCataclysmEmpireMapLayout::RiftMark(const UCataclysmEmpireRun* Run, int32 CityId)
{
	// THE RUN'S OWN LIST, BY `FCataclysmDungeon::IsARift`, and no new state. Issue #51 slice B2.
	const int32 Rifts = Run != nullptr ? Run->RiftsOn(CityId) : 0;
	if (Rifts <= 0)
	{
		return FString();
	}
	return Rifts == 1 ? FString(TEXT(", Rift")) : FString::Printf(TEXT(", %d Rifts"), Rifts);
}

FString UCataclysmEmpireMapLayout::VoidMark(const UCataclysmEmpireMap* Map, int32 CityId)
{
	const FCataclysmCity* City = Map != nullptr ? Map->Find(CityId) : nullptr;
	return City != nullptr && !City->bFallen && City->VoidStacks > 0
		? FString::Printf(TEXT("\nVoid %d/%d"), VoidStacksShown(*City), UCataclysmEmpireMap::VoidStacksToErase)
		: FString();
}

FString UCataclysmEmpireMapLayout::DungeonsMark(const UCataclysmEmpireRun* Run, int32 CityId)
{
	const FCataclysmCity* City = Run != nullptr && Run->Map != nullptr ? Run->Map->Find(CityId) : nullptr;
	if (City == nullptr || City->bFallen || Run->Clock == nullptr)
	{
		return FString();
	}
	// THE CITY SCREEN'S OWN LIST, soonest first. One without a timer, which answers below nought, never hits.
	const TArray<int32> Standing = UCataclysmCityScreenLayout::DungeonIdsFor(Run, CityId);
	const int32* First = Standing.FindByPredicate([Run](int32 Id) { return Run->Clock->DaysUntilResolveFor(Id) >= 0.0f; });
	return First == nullptr
		? FString()
		: FString::Printf(TEXT("\n%d dungeon%s, %s"), Standing.Num(), Standing.Num() == 1 ? TEXT("") : TEXT("s"), *DaysLeftShown(Run, *First));
}

float UCataclysmEmpireMapLayout::CityLabelScale(const UCataclysmEmpireRun* Run, int32 CityId, float Scale)
{
	const UCataclysmEmpireMap* Map = Run != nullptr ? Run->Map.Get() : nullptr;
	const FCataclysmCity* City = Map != nullptr ? Map->Find(CityId) : nullptr;
	const bool bOneLine = VoidMark(Map, CityId).IsEmpty() && DungeonsMark(Run, CityId).IsEmpty();
	return bOneLine && !(City != nullptr && City->bErased) ? Scale : Scale * TwoLineLabelShare;
}

int32 UCataclysmEmpireMapLayout::VoidStacksShown(const FCataclysmCity& City)
{
	return FMath::Min(City.VoidStacks, UCataclysmEmpireMap::VoidStacksToErase);
}

FString UCataclysmEmpireMapLayout::VoidStacksPart(const FCataclysmCity& City)
{
	return City.VoidStacks > 0
		? FString::Printf(TEXT("Void stacks %d / %d"), VoidStacksShown(City), UCataclysmEmpireMap::VoidStacksToErase)
		: FString();
}

int32 UCataclysmEmpireMapLayout::VoidStacksItsHitAdds(const UCataclysmEmpireRun* Run, int32 DungeonId)
{
	const FCataclysmDungeon* Dungeon = Run != nullptr ? Run->FindDungeon(DungeonId) : nullptr;
	const FCataclysmCity* City = Dungeon != nullptr && Run->Map != nullptr ? Run->Map->Find(Dungeon->CityId) : nullptr;
	if (City == nullptr || City->bFallen)
	{
		return 0;
	}
	if (Dungeon->IsHollow())
	{
		// EACH OF A HOLLOW'S HITS ADDS MORE THAN THE LAST.
		const FCataclysmDungeonTimer* Timer = Run->Clock != nullptr ? Run->Clock->FindTimer(DungeonId) : nullptr;
		return Dungeon->HollowStacksOnto(City->VoidStacks, Timer != nullptr ? Timer->TimesResolved + 1 : 1);
	}
	return Dungeon->AddsVoidStacks() ? Dungeon->VoidStacksItAdds() : 0;
}

FString UCataclysmEmpireMapLayout::CityLossWords(const UCataclysmEmpireRun* Run, int32 CityId, const FString& Name,
												 float DefenceLost, float PopulationLost, int32 VoidStacksAdded)
{
	const FString Points =
		FString::Printf(TEXT("lost %.0f defence and %.0f people"), DefenceLost, PopulationLost);
	const FCataclysmCity* City = Run != nullptr && Run->Map != nullptr ? Run->Map->Find(CityId) : nullptr;
	if (VoidStacksAdded <= 0 || City == nullptr)
	{
		return FString::Printf(TEXT("%s %s"), *Name, *Points);
	}
	const FString Stacks = FString::Printf(TEXT("took %d Void stack%s%s (%d / %d)"), VoidStacksAdded,
										   VoidStacksAdded == 1 ? TEXT("") : TEXT("s"),
										   City->bErased ? TEXT(" and was erased") : TEXT(""), VoidStacksShown(*City),
										   UCataclysmEmpireMap::VoidStacksToErase);
	return City->bErased || (DefenceLost <= 0.0f && PopulationLost <= 0.0f)
		? FString::Printf(TEXT("%s %s"), *Name, *Stacks)
		: FString::Printf(TEXT("%s %s and %s"), *Name, *Points, *Stacks);
}

FString UCataclysmEmpireMapLayout::StandingPart(const UCataclysmEmpireRun* Run)
{
	if (Run == nullptr || Run->Map == nullptr)
	{
		return FString();
	}

	return StandingWords(Run->DungeonCount(), QuestDungeonsStanding(Run));
}

FString UCataclysmEmpireMapLayout::StandingWords(int32 Standing, int32 QuestStanding)
{
	// NOTHING IN BRACKETS WHEN NO QUEST DUNGEON STANDS. Issue #2800, ruled 2026-11-21.
	const FString Kinds = QuestStanding > 0 ? FString::Printf(TEXT(" (%d Quest)"), QuestStanding) : FString();
	return FString::Printf(TEXT("%d dungeon%s standing%s"), Standing, Standing == 1 ? TEXT("") : TEXT("s"), *Kinds);
}

int32 UCataclysmEmpireMapLayout::QuestDungeonsStanding(const UCataclysmEmpireRun* Run)
{
	// THE RUN'S OWN LIST, BY EACH DUNGEON'S KIND, and no new state. Issue #2800, ruled 2026-11-21.
	int32 Quest = 0;
	if (Run != nullptr)
	{
		for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
		{
			Quest += Dungeon.Type == ECataclysmDungeonType::Quest ? 1 : 0;
		}
	}
	return Quest;
}

FString UCataclysmEmpireMapLayout::CityDetailDungeonLine(const UCataclysmEmpireRun* Run, int32 DungeonId)
{
	const FCataclysmDungeon* Dungeon = Run != nullptr ? Run->FindDungeon(DungeonId) : nullptr;
	if (Dungeon == nullptr || Run->Clock == nullptr)
	{
		return FString();
	}

	// EVERY FORM NAMES THE WALK AFTER THE FLOORS AND BEFORE THE DAYS LEFT, since 2026-12-03 (`WalkPartFor`): what the
	// run charges to walk it, after the empire upgrade tree and city upgrades. The days left are the resolve countdown,
	// which scales with depth and never with the walk.
	const FString Walk = WalkPartFor(Run, DungeonId);

	// A RIFT IS NAMED AS ONE, WITH THE DAYS UNTIL IT NEXT SENDS A DUNGEON, since issue #51 slice B2: "Infernal Rift of 4
	// floors, walk 4 days, 3 days left, sends a dungeon in 2 days". "Infernal Rift" is the floor panel's name for it
	// (slice B1). Its sub-type is not named: every Rift is Sacrificial.
	if (Dungeon->IsARift())
	{
		const int32 Sends = Run->DaysUntilRiftSends(DungeonId);
		return FString::Printf(TEXT("Infernal Rift of %d floors, %s, %s left, sends a dungeon in %s"), Dungeon->Floors, *Walk,
							   *DaysLeftShown(Run, DungeonId), *DaysShown(static_cast<float>(Sends)));
	}

	// WAR'S SIEGE SAYS WHAT WAITS ON ITS EIGHT FLOORS, since 2027-01-01. Its sub-type is not named twice: every one is a Siege.
	if (Dungeon->IsTheSiege())
	{
		return FString::Printf(TEXT("Siege Quest dungeon of %d floors: the army, the siege weapons, their commander, %s, %s left"),
							   Dungeon->Floors, *Walk, *DaysLeftShown(Run, DungeonId));
	}

	// AN ABOMINATION LAIR IS NAMED AS ONE, WITH HOW STRONG ITS ABOMINATION IS, since issue #51 slice B5: "Abomination
	// lair of 12 floors, walk 12 days, 9 days left, its Abomination 1.61 times as strong (3 cities lost, 2 Abominations
	// killed)". Its sub-type is not named: every lair is a Horde.
	if (Dungeon->IsALair())
	{
		return FString::Printf(TEXT("Abomination lair of %d floors, %s, %s left, %s"),
							   Dungeon->Floors, *Walk, *DaysLeftShown(Run, DungeonId),
							   *AbominationPartFor(Run, DungeonId));
	}

	// THE SUB-TYPE FOR EVERY DUNGEON, AND THE KIND AFTER IT FOR A QUEST DUNGEON ONLY. Issue #2800, ruled 2026-11-21.
	// `SubTypeName` answers nothing for `None`, so a dungeon without one reads as the line always did.
	TArray<FString> Words;
	const FString SubType = UCataclysmSurgeScheduler::SubTypeName(Dungeon->SubType);
	if (!SubType.IsEmpty())
	{
		Words.Add(SubType);
	}
	if (Dungeon->Type == ECataclysmDungeonType::Quest)
	{
		Words.Add(UCataclysmSurgeScheduler::KindName(Dungeon->Type));
	}
	Words.Add(TEXT("dungeon"));

	// AND WHAT A VOID DUNGEON WILL ADD TO ITS CITY, since 2026-12-30: one of them adds up to three of the ten that erase it.
	const int32 Adds = VoidStacksItsHitAdds(Run, DungeonId);
	const FString Then = Adds > 0
		? FString::Printf(TEXT(", then it adds %d Void stack%s"), Adds, Adds == 1 ? TEXT("") : TEXT("s"))
		: FString();
	return FString::Printf(TEXT("%s of %d floors, %s, %s left%s"), *FString::Join(Words, TEXT(" ")), Dungeon->Floors,
						   *Walk, *DaysLeftShown(Run, DungeonId), *Then);
}

TArray<FString> UCataclysmEmpireMapLayout::CityDetailDungeonLines(const UCataclysmEmpireRun* Run, int32 CityId, int32 PlayerScore)
{
	TArray<FString> Lines;
	const TArray<int32> Standing = UCataclysmCityScreenLayout::DungeonIdsFor(Run, CityId);
	for (int32 Index = 0; Index < FMath::Min(Standing.Num(), DetailDungeonsNamed); ++Index)
	{
		Lines.Add(FString::Printf(TEXT("%s   %s"), *CityDetailDungeonLine(Run, Standing[Index]),
								  *DungeonScoreAndRewardsLine(Run, Standing[Index], PlayerScore)));
	}
	if (const int32 More = Standing.Num() - DetailDungeonsNamed; More > 0)
	{
		Lines.Add(FString::Printf(TEXT("and %d more, which hit later: press the city to read about all of them"), More));
	}
	return Lines;
}

FString UCataclysmEmpireMapLayout::DetailAtFirst()
{
	return TEXT("Under a city's name: how many dungeons stand on it, and the days until the first of them hits it. Point at a city to "
				"read about them, press it to walk one.");
}

FString UCataclysmEmpireMapLayout::WalkDaysShown(float Days)
{
	return TEXT("walk ") + DaysShown(Days);
}

FString UCataclysmEmpireMapLayout::DaysShown(float Days)
{
	// WHOLE DAYS ONLY, the owner, 2026-12-21: "you can't have .x of a day". Every figure that comes here is whole already
	// (`UCataclysmEmpireRun::EffectiveWalkDaysFor`, a dungeon's timer); this rounds, so no caller can put a fraction on
	// the screen.
	const int64 Whole = FMath::RoundToInt64(static_cast<double>(UCataclysmDayClock::WholeDays(Days)));
	return FString::Printf(TEXT("%lld day%s"), Whole, Whole == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmEmpireMapLayout::DaysLeftShown(const UCataclysmEmpireRun* Run, int32 DungeonId)
{
	return Run != nullptr && Run->Clock != nullptr ? DaysShown(Run->Clock->DaysUntilResolveFor(DungeonId)) : FString();
}

FString UCataclysmEmpireMapLayout::AbominationPartFor(const UCataclysmEmpireRun* Run, int32 DungeonId)
{
	const FCataclysmDungeon* Dungeon = Run != nullptr ? Run->FindDungeon(DungeonId) : nullptr;
	if (Dungeon == nullptr || !Dungeon->IsALair())
	{
		return FString();
	}
	const float Stronger = Run->AbominationMultiplierFor(DungeonId);
	if (Stronger <= 1.0f)
	{
		return TEXT("its Abomination of its base strength");
	}
	TArray<FString> Because;
	if (const int32 Lost = Dungeon->CitiesFallenBefore; Lost > 0)
	{
		Because.Add(FString::Printf(TEXT("%d %s lost"), Lost, Lost == 1 ? TEXT("city") : TEXT("cities")));
	}
	if (const int32 Killed = Run->AbominationsKilled(); Killed > 0)
	{
		Because.Add(FString::Printf(TEXT("%d %s killed"), Killed, Killed == 1 ? TEXT("Abomination") : TEXT("Abominations")));
	}
	return FString::Printf(TEXT("its Abomination %.2f times as strong (%s)"), Stronger,
						   *FString::Join(Because, TEXT(", ")));
}

FString UCataclysmEmpireMapLayout::WalkPartFor(const UCataclysmEmpireRun* Run, int32 DungeonId)
{
	const FCataclysmDungeon* Dungeon = Run != nullptr ? Run->FindDungeon(DungeonId) : nullptr;
	return Dungeon != nullptr ? WalkDaysShown(Run->EffectiveWalkDaysFor(*Dungeon)) : FString();
}

FString UCataclysmEmpireMapLayout::ProgressLine(const UCataclysmEmpireRun* Run)
{
	// A RUN THAT HAS NOT BEGUN SAYS NOTHING, rather than "no dungeons cleared".
	// The two states look the same in the counters and are not the same thing,
	// and a screen with no run already says so in its own words.
	if (Run == nullptr || Run->Map == nullptr)
	{
		return FString();
	}

	const int32 Cleared = Run->DungeonsCleared;
	const int32 Objectives = Run->QuestObjectives;

	// THE PLURALS ARE WRITTEN OUT because this line is read by a person and
	// "1 Quest dungeons cleared" is the kind of thing that makes a screen look
	// unfinished.
	const FString ClearedPart = Cleared == 0
		? FString(TEXT("No dungeons cleared yet"))
		: FString::Printf(TEXT("%d dungeon%s cleared"), Cleared,
						  Cleared == 1 ? TEXT("") : TEXT("s"));

	// QUEST DUNGEONS CLEARED, NOT "QUEST OBJECTIVES". Issue #2800, ruled 2026-11-21: only a Quest dungeon's clear raises
	// `QuestObjectives`, and "1 quest objective" beside "2 dungeons standing" was read as one Quest dungeon standing.
	const FString ObjectivePart = Objectives == 0
		? FString(TEXT("no Quest dungeons cleared"))
		: FString::Printf(TEXT("%d Quest dungeon%s cleared"), Objectives,
						  Objectives == 1 ? TEXT("") : TEXT("s"));

	// HOW FAR THE PLAYER IS FROM THE CATACLYSM BOSS DUNGEON, since issue #1324
	// slice 6c: the Cataclysms finished of those the run faces, and then what
	// opens it or that it has opened. Nothing when the run faces none, which no
	// begun run does: `Begin` always draws at least one.
	const int32 Facing = Run->ActiveCataclysms.Num();
	if (Facing <= 0)
	{
		return FString::Printf(TEXT("%s, %s"), *ClearedPart, *ObjectivePart);
	}

	const int32 Finished = Run->CataclysmsComplete();

	// ONE BOSS FOR EACH CATACLYSM, since per-Cataclysm bosses slice S4 (2026-12-09): the boss dungeons standing, the
	// bosses defeated of those faced, and what opens the next. Until then one boss opened when half were finished.
	int32 Standing = 0;
	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		Standing += Dungeon.Type == ECataclysmDungeonType::Cataclysm ? 1 : 0;
	}
	const int32 Defeated = Run->StoppedCataclysms.Num();
	bool bMetAndNotOpened = false;
	for (const ECataclysmType Cataclysm : Run->LivingCataclysms())
	{
		// MET AND NOT OPENED: a run record from before version 4. See the header.
		bMetAndNotOpened |= Run->IsCataclysmComplete(Cataclysm) && !Run->HasHadItsBoss(Cataclysm);
	}

	FString BossPart;
	if (bMetAndNotOpened)
	{
		BossPart = TEXT("a boss dungeon opens on the next quest dungeon cleared");
	}
	else if (Standing > 0)
	{
		BossPart = FString::Printf(TEXT("%d Cataclysm boss dungeon%s open, %d of %d bosses defeated"), Standing,
								   Standing == 1 ? TEXT("") : TEXT("s"), Defeated, Facing);
	}
	else if (Defeated >= Facing)
	{
		BossPart = Facing == 1 ? FString(TEXT("the Cataclysm boss has been defeated"))
							   : FString(TEXT("every Cataclysm boss has been defeated"));
	}
	else if (Facing == 1)
	{
		BossPart = TEXT("its boss dungeon opens when it is finished");
	}
	else
	{
		BossPart = FString::Printf(TEXT("%d of %d bosses defeated; each Cataclysm's boss dungeon opens when it is "
										"finished"), Defeated, Facing);
	}

	return FString::Printf(TEXT("%s, %s, %d of %d Cataclysm%s finished; %s"),
						   *ClearedPart, *ObjectivePart, Finished, Facing,
						   Facing == 1 ? TEXT("") : TEXT("s"), *BossPart);
}

FString UCataclysmEmpireMapLayout::EmpirePointsText(double Points)
{
	// DOWN TO A TENTH, after forgiving noise below a millionth: see the header.
	const double Tenths = FMath::FloorToDouble(FMath::Max(0.0, Points) * 10.0 + 1.0e-6);
	return FString::Printf(TEXT("%.1f"), Tenths / 10.0);
}

FString UCataclysmEmpireMapLayout::EmpirePointsShown(double Points)
{
	return FString::Printf(TEXT("%d"), UCataclysmEmpireTree::WholePointsIn(Points));
}

FString UCataclysmEmpireMapLayout::EmpirePointsLine(double Banked, double LastAwarded)
{
	// WHOLE POINTS, issue #3012: the owner, "Show whole, keep fractions (Rec.)".
	const FString Bank = FString::Printf(TEXT("%s empire points banked"), *EmpirePointsShown(Banked));

	// AN AWARD BELOW A WHOLE POINT IS NOT SHOWN: no clear yet this session, a defeat with nobody left living, or a clear
	// worth a fraction, which the bank keeps and the screen does not show (issue #3012). Shown, "+0" would read as a
	// fault in the award rather than as the rule.
	if (UCataclysmEmpireTree::WholePointsIn(LastAwarded) < 1)
	{
		return Bank;
	}

	return FString::Printf(TEXT("%s (+%s from the last dungeon defeated)"), *Bank, *EmpirePointsShown(LastAwarded));
}

FString UCataclysmEmpireMapLayout::EmpirePointsLineIn(const UObject* WorldContext, const UCataclysmEmpireRun* Run)
{
	// THE BANK `UCataclysmGameInstance::EmpireTreeHeldBy` NAMES: the partition's, or a Solo Self-Found character's own
	// since issue #2741 slice 1c. Until then a Solo Self-Found character's line read "Solo Self-Found: empire points are
	// not banked yet".
	FCataclysmHeldEmpireTree Held;
	if (!UCataclysmGameInstance::EmpireTreeHeldBy(WorldContext, Held))
	{
		return FString();
	}

	return EmpirePointsLine(*Held.Bank, Run != nullptr ? Run->LastEmpirePointsAwarded : 0.0);
}

FString UCataclysmEmpireMapLayout::GoldLine(int64 Held)
{
	return ACataclysmDroppedItem::GoldName(FMath::Max<int64>(0, Held));
}

FString UCataclysmEmpireMapLayout::GoldLineIn(const UObject* WorldContext)
{
	return UCataclysmGameInstance::GoldBalanceText(WorldContext);
}

FString UCataclysmEmpireMapLayout::DaysOwedLine(const UCataclysmEmpireRun* Run)
{
	const int32 Owed = Run != nullptr ? Run->DaysOwed() : 0;
	if (Owed <= 0)
	{
		return FString();
	}

	return Owed == 1
		? FString(TEXT("1 day passes when you leave"))
		: FString::Printf(TEXT("%d days pass when you leave"), Owed);
}

FString UCataclysmEmpireMapLayout::LastHitLine(const UCataclysmEmpireRun* Run)
{
	// NOTHING TO SAY: no run, a run that has not begun, or no hit and no move
	// yet. Day 0 is what `UCataclysmEmpireRun::Begin` writes, and no day of a
	// run is day 0.
	if (Run == nullptr || Run->Map == nullptr
		|| (Run->LastHitDay <= 0 && Run->LastMoveDay <= 0))
	{
		return FString();
	}

	// A FALL'S MOVE OF A QUEST DUNGEON, WHEN IT IS AT LEAST AS RECENT AS THE
	// LAST HIT. Since 2026-10-21 a Quest dungeon on a city that falls moves
	// rather than being absorbed, and without this line a player sees the city
	// lost and a Quest dungeon standing somewhere it was not. The later of the
	// two is shown; ON THE SAME DAY THE MOVE IS SHOWN, because a fall that
	// moved a dungeon is the larger event and the hit that felled the city is
	// usually the same story. The line the console prints for the day names
	// both.
	if (Run->LastMoveDay > 0 && Run->LastMoveDay >= Run->LastHitDay)
	{
		const FCataclysmCity* From = Run->Map->Find(Run->LastMoveFromCityId);
		const FCataclysmCity* To = Run->Map->Find(Run->LastMoveToCityId);
		const FString FromName = From != nullptr
			? From->Name : FString(TEXT("a city"));
		const FString ToName = To != nullptr
			? To->Name : FString(TEXT("a city"));

		// THE CITY THAT FELL IS THE CITY IT MOVED FROM, named twice so the
		// sentence says both where it was and why it left.
		return FString::Printf(
			TEXT("Day %d: a Quest dungeon moved from %s to %s because %s fell."),
			Run->LastMoveDay, *FromName, *ToName, *FromName);
	}

	// THE CITY IS NAMED AS THE MAP NAMES IT. A number nobody can look up says
	// nothing, and a city that cannot be found is still a hit worth a line.
	const FCataclysmCity* HitCity = Run->Map->Find(Run->LastHitCityId);
	const FString HitCityName = HitCity != nullptr
		? HitCity->Name : FString(TEXT("a city"));

	return Run->bLastHitWasAQuestTimer
		? FString::Printf(TEXT("Day %d: a Quest dungeon's timer hit %s."),
						  Run->LastHitDay, *HitCityName)
		: FString::Printf(TEXT("Day %d: a dungeon hit %s and left."),
						  Run->LastHitDay, *HitCityName);
}

FString UCataclysmEmpireMapLayout::LastDeathLine(const UCataclysmEmpireRun* Run)
{
	// NOTHING TO SAY: no run, a run that has not begun, or no death yet. ASKED OF THE DAYS THE DEATH COST AND NOT OF
	// ITS DAY: `Begin` writes 0 to both, and every death costs at least `DeathDayCostStandard`, 5 days, while a death
	// can be on day 0 since issue #2733 -- the first wave lands then, so a dungeon stands to be walked before any day
	// has passed, and a walk that owes no whole day leaves the death on the run's own day. Until #2733 this asked
	// `LastDeathDay <= 0`, because the first wave landed on day 1.
	if (Run == nullptr || Run->Map == nullptr || Run->LastDeathDaysCost <= 0)
	{
		return FString();
	}

	const FString Where = Run->LastDeathDungeonName.IsEmpty()
		? FString(TEXT("a dungeon")) : Run->LastDeathDungeonName;

	// THE WALK'S DAYS, AND THEN THE DEATH'S ON TOP OF THEM. "More" only when the walk ran some, so a walk that owed
	// no whole day does not read as if the death's days were added to something.
	const int32 Walk = Run->LastDeathWalkDays;
	const int32 Cost = Run->LastDeathDaysCost;
	const FString WalkPart = Walk <= 0
		? FString(TEXT("The walk owed no whole day"))
		: FString::Printf(TEXT("The walk's %d day%s ran"), Walk, Walk == 1 ? TEXT("") : TEXT("s"));
	const FString CostPart = FString::Printf(TEXT("the death cost %d %sday%s"), Cost,
											 Walk > 0 ? TEXT("more ") : TEXT(""), Cost == 1 ? TEXT("") : TEXT("s"));

	// EVERY CITY THE DEATH'S RESOLVE FELLED, BY THE MAP'S NAME FOR IT, joined as a sentence joins a list. A city that
	// cannot be found is still a city that fell.
	TArray<FString> Names;
	for (const int32 CityId : Run->LastDeathFallenCityIds)
	{
		const FCataclysmCity* City = Run->Map->Find(CityId);
		Names.Add(City != nullptr ? City->Name : FString(TEXT("a city")));
	}
	FString FellPart;
	if (Names.IsEmpty())
	{
		// AND WHAT THE CITY TOOK, when the death's resolve hit it. The coordinating session, 2026-12-23.
		FellPart = Run->LastDeathCityTook.IsEmpty() ? FString(TEXT("no city fell")) : Run->LastDeathCityTook;
	}
	else if (Names.Num() == 1)
	{
		FellPart = FString::Printf(TEXT("%s fell"), *Names[0]);
	}
	else
	{
		const FString Last = Names.Pop();
		FellPart = FString::Printf(TEXT("%s and %s fell"), *FString::Join(Names, TEXT(", ")), *Last);
	}

	return FString::Printf(TEXT("Day %d: you died in %s. %s, %s, and %s."),
						   Run->LastDeathDay, *Where, *WalkPart, *CostPart, *FellPart);
}

FString UCataclysmEmpireMapLayout::NameInASentence(ECataclysmType Cataclysm)
{
	return Cataclysm == ECataclysmType::Void ? FString(TEXT("the Void"))
											 : UCataclysmRoster::NameFor(Cataclysm).ToString();
}

FString UCataclysmEmpireMapLayout::LastClearLine(const UCataclysmEmpireRun* Run)
{
	// NOTHING TO SAY: no run, a run that has not begun, or no clear yet, which `INDEX_NONE` marks because a clear can be
	// on day 0. See `UCataclysmEmpireRun::LastClearDay`.
	if (Run == nullptr || Run->Map == nullptr || Run->LastClearDay == INDEX_NONE)
	{
		return FString();
	}

	const FString Where = Run->LastClearDungeonName.IsEmpty()
		? FString(TEXT("a dungeon")) : Run->LastClearDungeonName;
	const int32 Walk = Run->LastClearWalkDays;
	const FString WalkPart = Walk <= 0
		? FString(TEXT("The walk owed no whole day."))
		: FString::Printf(TEXT("The walk's %d day%s ran."), Walk, Walk == 1 ? TEXT("") : TEXT("s"));

	// AND WHAT A QUEST DUNGEON'S CLEAR TOOK OFF THE LAST BOSS, the owner's rule of 2026-12-23. While its Cataclysm waits
	// for ordinary dungeons to take, the clear found none, so the line says what will happen instead.
	FString WeakenedPart;
	if (Run->LastClearWeakenedTheBossOf != ECataclysmType::None)
	{
		const FString Whose = NameInASentence(Run->LastClearWeakenedTheBossOf);
		const int32 Owed = Run->ContributionsOwedToQuests.FindRef(Run->LastClearWeakenedTheBossOf);
		WeakenedPart = Owed <= 0
			? FString::Printf(TEXT(" It took the strength of one ordinary dungeon off the last boss of %s."), *Whose)
			: Owed == 1
			? FString::Printf(TEXT(" The next ordinary dungeon of %s will not strengthen its last boss."), *Whose)
			: FString::Printf(TEXT(" The next %d ordinary dungeons of %s will not strengthen its last boss."), Owed, *Whose);
	}

	return FString::Printf(TEXT("Day %d: you cleared %s. %s%s"), Run->LastClearDay, *Where, *WalkPart, *WeakenedPart);
}

namespace
{
	/** A city by the map's name for it, or "a city" when the map cannot find it. */
	FString CityNameIn(const UCataclysmEmpireRun& Run, int32 CityId)
	{
		const FCataclysmCity* City = Run.Map != nullptr ? Run.Map->Find(CityId) : nullptr;
		return City != nullptr ? City->Name : FString(TEXT("a city"));
	}

	/** "A", "A and B", "A, B and C", and past `DaysAwayCitiesNamed` names, "A, B, C and 2 more". */
	FString NamesJoined(const TArray<FString>& Names, int32 More)
	{
		TArray<FString> Shown = Names;
		if (More > 0)
		{
			Shown.Add(FString::Printf(TEXT("%d more"), More));
		}
		if (Shown.Num() <= 1)
		{
			return Shown.IsEmpty() ? FString() : Shown[0];
		}
		const FString Last = Shown.Pop();
		return FString::Printf(TEXT("%s and %s"), *FString::Join(Shown, TEXT(", ")), *Last);
	}
}

FString UCataclysmEmpireMapLayout::DaysAwayLine(const UCataclysmEmpireRun* Run)
{
	if (Run == nullptr || Run->Map == nullptr || !Run->LastDaysAway.HasEnded())
	{
		return FString();
	}
	const FCataclysmDaysAway& Away = Run->LastDaysAway;
	if (Away.ToDay <= Away.FromDay)
	{
		return TEXT("While you were away no day passed.");
	}

	TArray<FString> Parts;

	const auto WasErased = [Run](int32 CityId)
	{
		const FCataclysmCity* City = Run->Map->Find(CityId);
		return City != nullptr && City->bErased;
	};

	// THE CITIES HIT, at most `DaysAwayCitiesNamed` by name, in the order each was first hit, and the rest counted. THE ERASED
	// FIRST AND THEN THOSE THAT TOOK VOID STACKS: of a long walk's many cities, those two are never "2 more cities".
	TArray<FCataclysmCityLosses> InOrder = Away.Cities;
	const auto Rank = [&WasErased](const FCataclysmCityLosses& City)
	{
		return City.VoidStacksAdded <= 0 ? 2 : WasErased(City.CityId) ? 0 : 1;
	};
	InOrder.StableSort([&Rank](const FCataclysmCityLosses& A, const FCataclysmCityLosses& B) { return Rank(A) < Rank(B); });
	TArray<FString> Hit;
	for (int32 Index = 0; Index < InOrder.Num() && Index < DaysAwayCitiesNamed; ++Index)
	{
		const FCataclysmCityLosses& City = InOrder[Index];
		Hit.Add(CityLossWords(Run, City.CityId, CityNameIn(*Run, City.CityId), City.DefenceLost, City.PopulationLost,
							  City.VoidStacksAdded));
	}
	const int32 MoreHit = Away.Cities.Num() - Hit.Num();
	if (Hit.IsEmpty())
	{
		Parts.Add(TEXT("nothing was hit"));
	}
	else
	{
		FString Cities = FString::Join(Hit, TEXT(", "));
		if (MoreHit > 0)
		{
			Cities += FString::Printf(TEXT(", and %d more cit%s %s hit"), MoreHit, MoreHit == 1 ? TEXT("y") : TEXT("ies"),
									  MoreHit == 1 ? TEXT("was") : TEXT("were"));
		}
		Parts.Add(Cities);
	}

	// THE CITIES THAT FELL, named the same way. NOT AN ERASED ONE, which cannot be retaken: the part above says it was erased.
	const TArray<int32> Fallen = Away.Fallen.FilterByPredicate([&WasErased](int32 CityId) { return !WasErased(CityId); });
	TArray<FString> Fell;
	for (int32 Index = 0; Index < Fallen.Num() && Index < DaysAwayCitiesNamed; ++Index)
	{
		Fell.Add(CityNameIn(*Run, Fallen[Index]));
	}
	if (!Fell.IsEmpty())
	{
		Parts.Add(FString::Printf(TEXT("%s fell"), *NamesJoined(Fell, Fallen.Num() - Fell.Num())));
	}

	// AND THE SURGES, with the dungeons they landed.
	if (Away.Surges > 0)
	{
		Parts.Add(Away.Surges == 1
			? FString::Printf(TEXT("a surge brought %d dungeon%s"), Away.SurgeDungeons,
							  Away.SurgeDungeons == 1 ? TEXT("") : TEXT("s"))
			: FString::Printf(TEXT("%d surges brought %d dungeon%s"), Away.Surges, Away.SurgeDungeons,
							  Away.SurgeDungeons == 1 ? TEXT("") : TEXT("s")));
	}

	return FString::Printf(TEXT("While you were away, from day %d to day %d: %s."), Away.FromDay, Away.ToDay,
						   *FString::Join(Parts, TEXT("; ")));
}

FString UCataclysmEmpireMapLayout::TimersRunningOutText(const UCataclysmEmpireRun* Run, int32 Days)
{
	return Run != nullptr ? ForecastText(*Run, Days, Run->TimersRunningOutWithin(Days)) : FString();
}

FString UCataclysmEmpireMapLayout::TimersRunningOutTextUnder(UCataclysmEmpireRun* Run, int32 Days,
															 const FCataclysmEmpireTreeBonuses& Bonuses)
{
	return Run != nullptr && Days > 0 ? ForecastText(*Run, Days, Run->TimersRunningOutUnder(Bonuses, Days)) : FString();
}

FString UCataclysmEmpireMapLayout::ForecastText(const UCataclysmEmpireRun& Run, int32 Days,
												const TArray<FCataclysmTimerForecast>& Forecast)
{
	if (Forecast.IsEmpty())
	{
		return FString();
	}

	// EACH DUNGEON BY ITS NUMBER AND THE NAME THE PLAY LOOP GIVES IT, "13 (the dungeon on Outpost (-3,0))", then the city
	// it would hit and the day, soonest first.
	TArray<FString> Parts;
	for (const FCataclysmTimerForecast& Each : Forecast)
	{
		const FString Named = Run.NameOfDungeon(Each.DungeonId);
		Parts.Add(FString::Printf(TEXT("dungeon %d (%s) hits %s on day %d"), Each.DungeonId,
								  Named.IsEmpty() ? TEXT("a dungeon") : *Named, *CityNameIn(Run, Each.CityId), Each.Day));
	}
	const int32 Count = Forecast.Num();
	return FString::Printf(TEXT(" Within %d day%s, %d %s: %s."), Days, Days == 1 ? TEXT("") : TEXT("s"), Count,
						   Count == 1 ? TEXT("dungeon's timer runs out") : TEXT("dungeons' timers run out"),
						   *FString::Join(Parts, TEXT("; ")));
}

FString UCataclysmEmpireMapLayout::ReturnLine(const UCataclysmEmpireRun* Run)
{
	const FString Away = DaysAwayLine(Run);
	if (Away.IsEmpty())
	{
		return FString();
	}
	const FString Clear = Run->LastDaysAway.bEndedInAClear ? LastClearLine(Run) : FString();
	return Clear.IsEmpty() ? Away : FString::Printf(TEXT("%s %s"), *Clear, *Away);
}

FString UCataclysmEmpireMapLayout::LatestEventLine(const UCataclysmEmpireRun* Run)
{
	// THE DAY THE BOSS DUNGEON OPENED, or 0 while it has not, so a run without one compares as it did before issue
	// #1324 slice 6c: no death or hit is on a day below 0.
	const int32 OpenedDay = Run != nullptr && Run->bCataclysmDungeonOpened ? Run->CataclysmDungeonOpenedDay : 0;

	// THE DEATH WHILE NOTHING ELSE WITH A LINE IS MORE RECENT; on the same day, the death. See the header.
	//
	// WHETHER THERE WAS A DEATH IS ASKED OF THE DAYS IT COST AND NOT OF ITS DAY, as `LastDeathLine` asks it since
	// issue #2733 slice 1: the opening wave stands on day 0 since then, and a death in a walk that owes no whole day
	// is on the run's own day, so a death can be on day 0. At the starting rate entering a dungeon owes floor 1's day,
	// so that takes a walk made shorter than its floors, by a city upgrade or the empire tree. Until slice 3 this asked
	// `LastDeathDay > 0` and never showed such a death. Every death costs at least `DeathDayCostStandard` days.
	if (Run != nullptr && Run->LastDeathDaysCost > 0
		&& Run->LastDeathDay >= Run->LastHitDay && Run->LastDeathDay >= Run->LastMoveDay
		&& Run->LastDeathDay >= OpenedDay)
	{
		const FString Death = LastDeathLine(Run);
		if (!Death.IsEmpty())
		{
			return Death;
		}
	}

	// THEN THE OPENING WHILE NO HIT OR MOVE IS MORE RECENT; on the same day, the opening, which came after them.
	if (Run != nullptr && Run->bCataclysmDungeonOpened
		&& OpenedDay >= Run->LastHitDay && OpenedDay >= Run->LastMoveDay)
	{
		const FString Opened = CataclysmDungeonOpenedLine(Run);
		if (!Opened.IsEmpty())
		{
			return Opened;
		}
	}
	return LastHitLine(Run);
}

// ---------------------------------------------------------------------------
// The Cataclysm boss dungeon, which stands on no city -- issue #1324 slice 6c
// ---------------------------------------------------------------------------

FVector2D UCataclysmEmpireMapLayout::CataclysmDungeonMarkerPosition(float Scale)
{
	// THE CENTRE, A MARGIN IN FROM THE TOP AND THE LEFT. The margin is not scaled, as `ScaleToFit`'s is not, so the
	// marker and the diamond keep the same clear edge. See the header for why no city can be under it.
	const FVector2D Size = CataclysmDungeonMarkerSize(Scale);
	return FVector2D(FitMarginPx, FitMarginPx) + Size * 0.5;
}

FVector2D UCataclysmEmpireMapLayout::CataclysmDungeonMarkerSize(float Scale)
{
	return FVector2D(CataclysmDungeonMarkerWidthPx * Scale, CataclysmDungeonMarkerHeightPx * Scale);
}

FVector2D UCataclysmEmpireMapLayout::CataclysmDungeonWalkPosition(float Scale)
{
	// THE MARKER'S LEFT EDGE, AND THE GAP BELOW ITS BOTTOM EDGE. The margin is not scaled, as the marker's is not; the
	// gap is, so the two boxes keep their proportion as the map shrinks. See the header for why no city is under it.
	const FVector2D Marker = CataclysmDungeonMarkerSize(Scale);
	const FVector2D Size = CataclysmDungeonWalkSize(Scale);
	return FVector2D(FitMarginPx + Size.X * 0.5,
					 FitMarginPx + Marker.Y + CataclysmDungeonWalkGapPx * Scale + Size.Y * 0.5);
}

FVector2D UCataclysmEmpireMapLayout::CataclysmDungeonWalkSize(float Scale)
{
	return FVector2D(CityWidthPx, OneLineBoxHeightPx) * Scale;
}

int32 UCataclysmEmpireMapLayout::CataclysmBossesStanding(const UCataclysmEmpireRun* Run)
{
	int32 Standing = 0;
	while (CataclysmBossAt(Run, Standing) != nullptr)
	{
		++Standing;
	}
	return Standing;
}

const FCataclysmDungeon* UCataclysmEmpireMapLayout::CataclysmBossAt(const UCataclysmEmpireRun* Run, int32 BossIndex)
{
	if (Run == nullptr || Run->Map == nullptr || BossIndex < 0)
	{
		return nullptr;
	}
	int32 Seen = 0;
	for (const FCataclysmDungeon& Dungeon : Run->Dungeons)
	{
		if (Dungeon.Type == ECataclysmDungeonType::Cataclysm && Seen++ == BossIndex)
		{
			return &Dungeon;
		}
	}
	return nullptr;
}

FName UCataclysmEmpireMapLayout::CataclysmDungeonWalkButtonName(const UCataclysmEmpireRun* Run, int32 BossIndex)
{
	const FCataclysmDungeon* Boss = CataclysmBossAt(Run, BossIndex);
	return Boss != nullptr ? FCataclysmWalkFromTheScreen::ButtonNameFor(Boss->DungeonId) : FName(NAME_None);
}

FString UCataclysmEmpireMapLayout::CataclysmDungeonMarkerLabel(const UCataclysmEmpireRun* Run, int32 BossIndex)
{
	const FCataclysmDungeon* Boss = CataclysmBossAt(Run, BossIndex);
	if (Boss == nullptr)
	{
		return FString();
	}

	// THE ARENAS ON THE BOX, since slice S3 of issue #3037 (2026-12-04): the game walks one floor per arena, and the
	// floors are only the depth the dungeon is worth. A boss with no arenas, which only a run built by hand has, is
	// walked as its floors, so it shows them, as every boss did before S3.
	// SEVERAL STANDING, since each Cataclysm has its own boss (per-Cataclysm bosses slice S4): which of them the box
	// shows, and whose. A press on the box shows the next.
	const int32 Standing = CataclysmBossesStanding(Run);
	if (Standing > 1)
	{
		return FString::Printf(TEXT("Boss %d of %d: %s"), BossIndex + 1, Standing,
							   *UCataclysmRoster::NameFor(Boss->Cataclysm).ToString());
	}
	if (Boss->Arenas.Num() > 0)
	{
		return FString::Printf(TEXT("Cataclysm boss: %d arena%s"), Boss->Arenas.Num(),
							   Boss->Arenas.Num() == 1 ? TEXT("") : TEXT("s"));
	}
	return FString::Printf(TEXT("Cataclysm boss: %d floor%s"), Boss->Floors, Boss->Floors == 1 ? TEXT("") : TEXT("s"));
}

FString UCataclysmEmpireMapLayout::CataclysmDungeonBrief(const UCataclysmEmpireRun* Run, int32 BossIndex)
{
	const FCataclysmDungeon* Boss = CataclysmBossAt(Run, BossIndex);
	if (Boss == nullptr)
	{
		return FString();
	}

	// WHO SENT IT AND WHAT KIND IT IS, each left out when it says nothing: `None` has no Cataclysm to name and a
	// dungeon with no sub-type has none to show.
	TArray<FString> Marks;
	if (Boss->Cataclysm != ECataclysmType::None)
	{
		Marks.Add(UCataclysmRoster::NameFor(Boss->Cataclysm).ToString());
	}
	const FString SubType = UCataclysmSurgeScheduler::SubTypeName(Boss->SubType);
	if (!SubType.IsEmpty())
	{
		Marks.Add(SubType);
	}
	const FString Marked = Marks.IsEmpty()
		? FString()
		: FString::Printf(TEXT(" (%s)"), *FString::Join(Marks, TEXT(", ")));

	// THE ARENAS, AS THE BOX SHOWS THEM, since slice S3: one for each active Cataclysm, which is what is walked. AND EACH
	// ARENA'S BOSS AND WHAT IT HAS TAKEN, in the order they are fought, since slice S7 (`ArenaBossLine`), so the player
	// can see it before entering.
	if (Boss->Arenas.Num() > 0)
	{
		TArray<FString> Arenas;
		for (int32 Index = 0; Index < Boss->Arenas.Num(); ++Index)
		{
			Arenas.Add(ArenaBossLine(Run, Index, BossIndex));
		}
		// ONE ARENA FOR EACH CATACLYSM ITS DEATH STOPS: its own, since each Cataclysm has its own boss (per-Cataclysm
		// bosses slice S4), and every one faced for a boss an old save holds. AND, WITH SEVERAL STANDING, THAT A PRESS
		// ON THE BOX SHOWS THE NEXT.
		const int32 Standing = CataclysmBossesStanding(Run);
		const FString Next = Standing > 1
			? FString::Printf(TEXT(" Press this box for the next of the %d boss dungeons standing."), Standing)
			: FString();
		return FString::Printf(
			TEXT("The Cataclysm boss dungeon%s: %d arena%s, one for each Cataclysm its death stops, %s. %s It stands on "
				 "no city and never resolves. Walk, under this box, enters it.%s"),
			*Marked, Boss->Arenas.Num(), Boss->Arenas.Num() == 1 ? TEXT("") : TEXT("s"),
			*WalkPartFor(Run, Boss->DungeonId), *FString::Join(Arenas, TEXT(" ")), *Next);
	}

	// A BOSS WITH NO ARENAS, which only a run built by hand has, as every boss read before S3. THE FLOORS THE ORDINARY
	// DUNGEONS ADDED, which are the dungeon's floors less the ones it rolled. Never below none, whatever a hand-built
	// run holds.
	const int32 Added = FMath::Max(0, Boss->Floors - Run->CataclysmDungeonBaseFloors);
	FString AddedPart;
	if (Added == 0)
	{
		AddedPart = TEXT("as it rolled");
	}
	else if (Added == 1)
	{
		AddedPart = TEXT("1 of them added by an ordinary dungeon defeated");
	}
	else
	{
		AddedPart = FString::Printf(TEXT("%d of them added by ordinary dungeons defeated"), Added);
	}

	// AND WHAT ENTERS IT: the Walk box under this one, since issue #2715. Until then nothing entered a dungeon from this
	// map, and the line named the console command that did.
	// AND THE WALK, since 2026-12-03 (`WalkPartFor`): it has no days left, since it never resolves, so the walk is the
	// one figure of days it has.
	return FString::Printf(
		TEXT("The Cataclysm boss dungeon%s: %d floor%s, %s, %s. Every ordinary dungeon defeated adds a floor. It stands "
			 "on no city and never resolves. Walk, under this box, enters it."),
		*Marked, Boss->Floors, Boss->Floors == 1 ? TEXT("") : TEXT("s"), *AddedPart,
		*WalkPartFor(Run, Boss->DungeonId));
}

// A NAMED NAMESPACE AND NOT AN ANONYMOUS ONE: a unity build joins this file to others, and an anonymous namespace is
// shared between them.
namespace CataclysmArenaBossLineText
{
	using ESub = ECataclysmDungeonSubType;

	/** A count is whole within the strength's own tolerance, since a share is a float (R3). */
	static bool IsWhole(float Count)
	{
		return FMath::Abs(Count - FMath::RoundToFloat(Count)) < FCataclysmArenaBossStrength::WholeNumberTolerance;
	}

	/** "7 Elite dungeons", "1 Elite dungeon", "1.5 Elite dungeons"; with no kind, "9 dungeons". */
	static FString Dungeons(float Count, const FString& Kind)
	{
		const FString Number =
			IsWhole(Count) ? FString::FromInt(FMath::RoundToInt(Count)) : FString::Printf(TEXT("%.1f"), Count);
		const bool bOne = IsWhole(Count) && FMath::RoundToInt(Count) == 1;
		return FString::Printf(TEXT("%s %s%sdungeon%s"), *Number, *Kind, Kind.IsEmpty() ? TEXT("") : TEXT(" "),
							   bOne ? TEXT("") : TEXT("s"));
	}

	/** A multiplier as the whole percent it adds, compounded as the fight applies it (R2). */
	static int32 PercentOf(float Multiplier)
	{
		return FMath::RoundToInt((Multiplier - 1.0f) * 100.0f);
	}

	/** What `Count` of one sub-type ALONE does to the boss: the fight's arithmetic on that sub-type only. */
	static FCataclysmArenaBossStrength Only(ESub SubType, float Count, bool bCalls)
	{
		FCataclysmArenaContributions Held;
		Held.BySubType.Add(SubType, Count);
		return FCataclysmArenaBossStrength::For(Held, bCalls);
	}
}

FString UCataclysmEmpireMapLayout::ArenaBossLine(const UCataclysmEmpireRun* Run, int32 ArenaIndex, int32 BossIndex)
{
	using namespace CataclysmArenaBossLineText;

	const FCataclysmDungeon* Boss = CataclysmBossAt(Run, BossIndex);
	if (Boss == nullptr || !Boss->Arenas.IsValidIndex(ArenaIndex))
	{
		return FString();
	}
	const ECataclysmType Arena = Boss->Arenas[ArenaIndex];

	// THE BOSS THE FIGHT PLACES, read from its class's default object: its own name, or its row's (R8).
	const TSubclassOf<ACataclysmEnemyCharacter> Class = ACataclysmDungeonGameMode::CataclysmBossClassFor(Arena);
	const ACataclysmEnemyCharacter* Default = Class ? Class->GetDefaultObject<ACataclysmEnemyCharacter>() : nullptr;
	FString Name = Default != nullptr ? Default->NameInsteadOfItsRow() : FString();
	if (Name.IsEmpty() && Default != nullptr)
	{
		Name = Default->ArchetypeRow.ToString();
	}
	const bool bCalls = Default != nullptr
		&& (FCataclysmArenaBossStrength::Calls(Default->EnemyAbilities()) || Default->TakesHordeAsMoreOfItsOwn());
	// THE DEATH BOSS, whose Horde raises headstones and Risen and not a call (2026-12-11).
	const bool bHeadstones = Cast<ACataclysmGraveGatekeeperCharacter>(Default) != nullptr;
	if (bHeadstones)
	{
		// AS LARGE AS IT GETS, whatever was killed in the lairs, so the player does not count them against this fight.
		Name += TEXT(" in its full form");
	}
	// THE WARLORD, whose Horde plants Siege Standards at each Reforged (slice L3 of the War boss, ruling U13).
	const bool bStandards = Cast<ACataclysmWarlordCharacter>(Default) != nullptr;

	const FCataclysmArenaContributions Held =
		UCataclysmEmpireRun::ContributionsToTheArenaOf(Arena, Boss->Arenas, Run->CataclysmContributions);
	const auto Kind = [](ESub SubType) { return UCataclysmSurgeScheduler::SubTypeName(SubType); };

	TArray<FString> Parts;
	int32 HealthSources = 0;
	int32 DamageSources = 0;

	if (const float Elite = Held.Of(ESub::Elite); Elite > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("health +%d%% from %s"), PercentOf(Only(ESub::Elite, Elite, bCalls).HealthMultiplier),
								  *Dungeons(Elite, Kind(ESub::Elite))));
		++HealthSources;
	}
	if (const float Sacrificial = Held.Of(ESub::Sacrificial); Sacrificial > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("damage +%d%% from %s"),
								  PercentOf(Only(ESub::Sacrificial, Sacrificial, bCalls).DamageMultiplier),
								  *Dungeons(Sacrificial, Kind(ESub::Sacrificial))));
		++DamageSources;
	}
	if (const float Timed = Held.Of(ESub::Timed); Timed > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("attack speed +%d%% from %s"),
								  PercentOf(Only(ESub::Timed, Timed, bCalls).AttackSpeedMultiplier),
								  *Dungeons(Timed, Kind(ESub::Timed))));
	}
	if (const float Siege = Held.Of(ESub::Siege); Siege > 0.0f)
	{
		Parts.Add(FString::Printf(TEXT("armour +%d%% from %s"), PercentOf(Only(ESub::Siege, Siege, bCalls).ArmourMultiplier),
								  *Dungeons(Siege, Kind(ESub::Siege))));
	}
	if (const float Horde = Held.Of(ESub::Horde); Horde > 0.0f)
	{
		// A BOSS THAT CALLS takes more per call for every 4; ONE THAT CALLS NOTHING takes health (R5).
		const FCataclysmArenaBossStrength Strength = Only(ESub::Horde, Horde, bCalls);
		if (!bCalls)
		{
			Parts.Add(FString::Printf(TEXT("health +%d%% from %s, since it calls nothing"),
									  PercentOf(Strength.HealthMultiplier), *Dungeons(Horde, Kind(ESub::Horde))));
			++HealthSources;
		}
		else if (bHeadstones)
		{
			// THE DEATH BOSS CALLS NOTHING ITSELF: its Horde is headstones and Risen, read where its fight reads them
			// (`ACataclysmDungeonGameMode::StepTheHeadstones`). Its Call the Damned is kept in its list, never chosen.
			// THE HEADSTONES ARE HELD TO WHAT THE YARD CAN DRAW (`ExtraAtTheStart`, 6 at most) and the Risen are not, so the
			// line never promises a headstone the fight does not draw (ruling A, 2026-12-11).
			const int32 More = Strength.ExtraCreaturesPerCall;
			const int32 Stones = FCataclysmGraveyardHeadstones::ExtraAtTheStart(More);
			Parts.Add(More > 0
				? FString::Printf(TEXT("%d more headstone%s at the start, and %d more Risen at once, from %s"), Stones,
								  Stones == 1 ? TEXT("") : TEXT("s"), More, *Dungeons(Horde, Kind(ESub::Horde)))
				: FString::Printf(TEXT("%s, one more headstone at the start and one more Risen at once at %d"),
								  *Dungeons(Horde, Kind(ESub::Horde)), FCataclysmArenaBossStrength::HordePerCreature));
		}
		else if (bStandards)
		{
			const int32 More = Strength.ExtraCreaturesPerCall;
			Parts.Add(More > 0
				? FString::Printf(TEXT("%d more Siege Standard%s at each Reforged from %s"), More,
								  More == 1 ? TEXT("") : TEXT("s"), *Dungeons(Horde, Kind(ESub::Horde)))
				: FString::Printf(TEXT("%s, one more Siege Standard at each Reforged at %d"),
								  *Dungeons(Horde, Kind(ESub::Horde)), FCataclysmArenaBossStrength::HordePerCreature));
		}
		else if (Strength.ExtraCreaturesPerCall > 0)
		{
			Parts.Add(FString::Printf(TEXT("%d more creature%s per call from %s"), Strength.ExtraCreaturesPerCall,
									  Strength.ExtraCreaturesPerCall == 1 ? TEXT("") : TEXT("s"),
									  *Dungeons(Horde, Kind(ESub::Horde))));
		}
		else
		{
			Parts.Add(FString::Printf(TEXT("%s, one more creature per call at %d"), *Dungeons(Horde, Kind(ESub::Horde)),
									  FCataclysmArenaBossStrength::HordePerCreature));
		}
	}
	if (const float Volatile = Held.Of(ESub::Volatile); Volatile > 0.0f)
	{
		const int32 More = Only(ESub::Volatile, Volatile, bCalls).ExtraModifiers;
		Parts.Add(More > 0
			? FString::Printf(TEXT("%d more enemy modifier%s from %s"), More, More == 1 ? TEXT("") : TEXT("s"),
							  *Dungeons(Volatile, Kind(ESub::Volatile)))
			: FString::Printf(TEXT("%s, one more enemy modifier at %d"), *Dungeons(Volatile, Kind(ESub::Volatile)),
							  FCataclysmArenaBossStrength::VolatilePerModifier));
	}
	// THE LAST ARENA'S BOSS DROPS THE HOARD (slice S6), so its Cow Level contributions are named in the hoard's sentence
	// as the item quantity they add, and not here (ruling R6 of 2026-12-05). In an earlier arena they give nothing.
	// AND ONLY THE BOSS WHOSE DEATH WINS THE RUN DROPS IT, since each Cataclysm has its own boss (per-Cataclysm bosses
	// slice S4, `UCataclysmEmpireRun::ClearWinsTheRun`).
	const bool bLast = ArenaIndex == Boss->Arenas.Num() - 1 && Run->ClearWinsTheRun(*Boss);
	const float CowLevel = Held.Of(ESub::CowLevel);
	if (CowLevel > 0.0f && !bLast)
	{
		Parts.Add(FString::Printf(TEXT("no strength from %s"), *Dungeons(CowLevel, Kind(ESub::CowLevel))));
	}
	if (const float Unrecorded = Held.Of(ESub::None); Unrecorded > 0.0f)
	{
		const FCataclysmArenaBossStrength Strength = Only(ESub::None, Unrecorded, bCalls);
		Parts.Add(FString::Printf(TEXT("health +%d%% and damage +%d%% from %s whose kind was not recorded"),
								  PercentOf(Strength.HealthMultiplier), PercentOf(Strength.DamageMultiplier),
								  *Dungeons(Unrecorded, FString())));
		++HealthSources;
		++DamageSources;
	}

	// A STATISTIC TWO SUB-TYPES RAISE, IN ALL, as the fight compounds them (R4).
	if (HealthSources > 1 || DamageSources > 1)
	{
		const FCataclysmArenaBossStrength All = FCataclysmArenaBossStrength::For(Held, bCalls);
		if (HealthSources > 1)
		{
			Parts.Add(FString::Printf(TEXT("health +%d%% in all"), PercentOf(All.HealthMultiplier)));
		}
		if (DamageSources > 1)
		{
			Parts.Add(FString::Printf(TEXT("damage +%d%% in all"), PercentOf(All.DamageMultiplier)));
		}
	}

	// A LAST ARENA THAT HOLDS ONLY COW LEVEL has taken something, which its hoard's sentence names, and no strength.
	const FString Taken = !Parts.IsEmpty()
		? FString::Join(Parts, TEXT("; "))
		: FString(CowLevel > 0.0f ? TEXT("has taken no strength") : TEXT("has taken nothing"));
	// THE ABILITY LEVEL AFTER THE NAME, once there is one (ruling C5, 2026-12-11): every sub-type counts towards it.
	const int32 Level = FCataclysmArenaBossStrength::For(Held, bCalls).AbilityLevel;
	const FString AtLevel = Level > 0 ? FString::Printf(TEXT(", ability level %d"), Level) : FString();
	const FString Line = FString::Printf(TEXT("Arena %d, %s (%s)%s: %s."), ArenaIndex + 1, *Name,
										 *UCataclysmRoster::NameFor(Arena).ToString(), *AtLevel, *Taken);

	// AND THE LAST ARENA'S SENTENCE ENDS WITH WHAT ITS HOARD WILL HOLD (ruling R6 of 2026-12-05).
	return bLast ? FString::Printf(TEXT("%s %s"), *Line, *HoardSentence(Run->DifficultyTier, Held)) : Line;
}

FString UCataclysmEmpireMapLayout::HoardSentence(int32 DifficultyTier, const FCataclysmArenaContributions& Held)
{
	using namespace CataclysmArenaBossLineText;

	// WHAT THE FIGHT DROPS, ASKED AS THE FIGHT ASKS IT (`ACataclysmDungeonGameMode`'s hoard, slice S6): the items, all
	// of the tier's best rarity, and of them at most the tier's guaranteed upgrades. How many ARE upgrades is
	// decided against what the player wears when the boss dies, so it is given as a maximum (ruling R6 of 2026-12-05).
	const int32 Items = FCataclysmHoard::ItemsAt(DifficultyTier, Held);
	const int32 Upgrades = FMath::Min(FCataclysmHoard::UpgradesAt(DifficultyTier), Items);
	const FString Rarity = UCataclysmItemName::RarityWord(UCataclysmDropRoll::TierBestRarity(DifficultyTier));
	const FString UpTo = Upgrades == 1
		? FString(TEXT("up to 1 of them an upgrade"))
		: FString::Printf(TEXT("up to %d of them upgrades"), Upgrades);
	FString Sentence = FString::Printf(TEXT("Its hoard: %d %s item%s, %s over what you wear when it drops"), Items,
									   *Rarity, Items == 1 ? TEXT("") : TEXT("s"), *UpTo);

	// THE COW LEVEL'S QUANTITY, each on top of the 2% every contribution adds (the hoard's ruling R1 of 2026-12-04).
	if (const float CowLevel = Held.Of(ESub::CowLevel); CowLevel > 0.0f)
	{
		Sentence += FString::Printf(TEXT(", with +%d%% hoard items each from %s"),
									FMath::RoundToInt(FCataclysmHoard::QuantityPerCowLevelContribution * 100.0f),
									*Dungeons(CowLevel, UCataclysmSurgeScheduler::SubTypeName(ESub::CowLevel)));
	}
	return Sentence + TEXT(".");
}

FString UCataclysmEmpireMapLayout::CataclysmDungeonOpenedLine(const UCataclysmEmpireRun* Run)
{
	if (Run == nullptr || Run->Map == nullptr || !Run->bCataclysmDungeonOpened)
	{
		return FString();
	}

	return FString::Printf(TEXT("Day %d: the Cataclysm boss dungeon opened."), Run->CataclysmDungeonOpenedDay);
}

// ---------------------------------------------------------------------------
// The button that opens the empire upgrade tree -- issue #2741 slice 2
// ---------------------------------------------------------------------------

FVector2D UCataclysmEmpireMapLayout::EmpireTreeButtonPosition(float Scale, FVector2D PanelSize)
{
	// THE CENTRE, A MARGIN IN FROM THE TOP AND THE RIGHT: the boss marker's corner, mirrored. The margin is not
	// scaled, as the marker's is not. See the header for why no city can be under it.
	const FVector2D Size = EmpireTreeButtonSize(Scale);
	return FVector2D(PanelSize.X - FitMarginPx - Size.X * 0.5, FitMarginPx + Size.Y * 0.5);
}

FVector2D UCataclysmEmpireMapLayout::EmpireTreeButtonSize(float Scale)
{
	return FVector2D(EmpireTreeButtonWidthPx * Scale, EmpireTreeButtonHeightPx * Scale);
}

FString UCataclysmEmpireMapLayout::EmpireTreeButtonText()
{
	return TEXT("Empire upgrade tree");
}

FString UCataclysmEmpireMapLayout::EmpireTreeButtonBrief()
{
	return TEXT("The empire upgrade tree: empire upgrade points are spent there. It can be read at any time and "
				"changed in the capital, not during a walk.");
}

FVector2D UCataclysmEmpireMapLayout::ForgeButtonPosition(float Scale, FVector2D PanelSize)
{
	// THE WALK BOX'S ARITHMETIC, MIRRORED: against the right margin, the tree's button's height and the Walk box's gap
	// below the top margin.
	const FVector2D Tree = EmpireTreeButtonSize(Scale);
	const FVector2D Size = ForgeButtonSize(Scale);
	return FVector2D(PanelSize.X - FitMarginPx - Size.X * 0.5,
					 FitMarginPx + Tree.Y + CataclysmDungeonWalkGapPx * Scale + Size.Y * 0.5);
}

FVector2D UCataclysmEmpireMapLayout::ForgeButtonSize(float Scale)
{
	return FVector2D(CityWidthPx, OneLineBoxHeightPx) * Scale;
}

FString UCataclysmEmpireMapLayout::ForgeButtonText()
{
	return TEXT("Forge");
}

FString UCataclysmEmpireMapLayout::ForgeButtonBrief()
{
	return TEXT("The Cataclysmic Forge: raise a piece of gear a level with two upgrade stones, or combine two stones "
				"into one of the next level. It can be read at any time and used in the capital, not during a walk.");
}

FVector2D UCataclysmEmpireMapLayout::MerchantButtonPosition(float Scale, FVector2D PanelSize)
{
	// THE FORGE'S PLACE, ONE BUTTON AND ONE GAP LOWER, as the forge's is one button and one gap under the tree's.
	const FVector2D Forge = ForgeButtonPosition(Scale, PanelSize);
	const FVector2D Size = MerchantButtonSize(Scale);
	return FVector2D(Forge.X, Forge.Y + ForgeButtonSize(Scale).Y * 0.5 + CataclysmDungeonWalkGapPx * Scale + Size.Y * 0.5);
}

FVector2D UCataclysmEmpireMapLayout::MerchantButtonSize(float Scale)
{
	return ForgeButtonSize(Scale);
}

FString UCataclysmEmpireMapLayout::MerchantButtonText()
{
	return TEXT("Merchant");
}

FString UCataclysmEmpireMapLayout::MerchantButtonBrief()
{
	return TEXT("The merchant: sell a carried piece of gear for gold, by its rarity and upgrade level. It can be read at "
				"any time and used in the capital, not during a walk. A sale costs no day.");
}

FString UCataclysmEmpireMapLayout::LastRunWonLine(const UCataclysmEmpireRun* Run)
{
	// NOTHING TO SAY: no run, a run that has not begun, or no win before it. Day 0 is what `Begin` writes, and no run
	// is won on day 0 in play: a win is the boss dungeon's clear, the win's day adds the whole days its walk owed
	// (`WonDay` in `UCataclysmEmpireRun::ClearDungeon`), and that walk is one day or more
	// (`UCataclysmEmpireRun::DeepenCataclysmDungeon`). Issue #1324 slice 6e. Until issue #2733 this gave the reason as
	// "the first wave lands on day 1", which stopped being true when the first wave moved to day 0.
	if (Run == nullptr || Run->Clock == nullptr || Run->LastRunWonDay <= 0)
	{
		return FString();
	}

	// THE CATACLYSM AS THE DESIGN NAMES IT: "The Void" with its article, the other seven by their names.
	const FString Against = Run->LastRunWonCataclysm == ECataclysmType::Void
		? FString(TEXT("The Void"))
		: UCataclysmRoster::NameFor(Run->LastRunWonCataclysm).ToString();

	// THE POINTS, OR WHY THERE WERE NONE: a boss defeated before pays nothing (ruling R4). AND ABOVE TIER 1 A WON RUN
	// KILLED ONE BOSS FOR EACH CATACLYSM IT FACED, each paying its first defeat (per-Cataclysm bosses slice S3), so
	// none paid means every one of them had been defeated before.
	FString PointsPart;
	if (Run->LastRunWonPassivePoints > 0)
	{
		PointsPart = FString::Printf(TEXT("+%d passive points."), Run->LastRunWonPassivePoints);
	}
	else if (Run->LastRunWonTier > 1)
	{
		PointsPart = TEXT("Every boss it killed had been defeated before, so no passive points.");
	}
	else
	{
		PointsPart = FString::Printf(TEXT("%s's boss was defeated before, so no passive points."), *Against);
	}

	// WHAT THIS RUN FACES. One more than the won run, except at the top of the ladder, where it is the same eight.
	const int32 Faces = Run->ActiveCataclysms.Num();
	const FString FacesPart = Faces <= Run->LastRunWonTier
		? FString::Printf(TEXT("This run faces the same %d Cataclysms: tier %d is the highest."), Faces,
						  Run->LastRunWonTier)
		: FString::Printf(TEXT("This run faces %d Cataclysm%s."), Faces, Faces == 1 ? TEXT("") : TEXT("s"));

	return FString::Printf(TEXT("Run won on day %d at tier %d against %s. %s %s"), Run->LastRunWonDay,
						   Run->LastRunWonTier, *Against, *PointsPart, *FacesPart);
}

FString UCataclysmEmpireMapLayout::LastRunLostLine(const UCataclysmEmpireRun* Run)
{
	// NOTHING TO SAY: no run, a run that has not begun, or no loss before it. Asked by the tier, which is 1 or more for
	// any lost run, rather than by the day: a loss on day 0 is possible when the boss is walked on the first day.
	if (Run == nullptr || Run->Clock == nullptr || Run->LastRunLostTier <= 0)
	{
		return FString();
	}

	// THE CATACLYSMS THIS RUN REPLAYS, BY NAME, as the design names them: "The Void" with its article.
	FString Against;
	const int32 Count = Run->ActiveCataclysms.Num();
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const ECataclysmType Each = Run->ActiveCataclysms[Index];
		const FString Name =
			Each == ECataclysmType::Void ? FString(TEXT("The Void")) : UCataclysmRoster::NameFor(Each).ToString();
		Against += Index == 0 ? Name : (Index == Count - 1 ? FString(TEXT(" and ")) : FString(TEXT(", "))) + Name;
	}

	// WHERE: an arena of the Cataclysm dungeon, or a floor of a dungeon with a name, where only the corrupted double's kill
	// loses a run. AND HOW, when it was the double. Issue #2693.
	const FString Where = Run->LastRunLostDungeon.IsEmpty()
		? FString::Printf(TEXT("in arena %d of %d of the Cataclysm dungeon"), Run->LastRunLostArena, Run->LastRunLostArenas)
		: FString::Printf(TEXT("on floor %d of %d of %s"), Run->LastRunLostArena, Run->LastRunLostArenas,
						  *Run->LastRunLostDungeon);
	return FString::Printf(TEXT("Run lost on day %d at tier %d: %s %s. This run replays tier %d against %s."),
						   Run->LastRunLostDay, Run->LastRunLostTier,
						   Run->bLastRunLostToTheDouble ? TEXT("killed by your corrupted double") : TEXT("died"), *Where,
						   Run->LastRunLostTier, *Against);
}

FString UCataclysmEmpireMapLayout::StillPastTheThresholdLineIn(const UObject* WorldContext, const UCataclysmEmpireRun* Run)
{
	if (Run == nullptr || !Run->bLastRunLostToTheDouble)
	{
		return FString();
	}
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const APlayerController* Controller = World ? World->GetFirstPlayerController() : nullptr;
	const ACataclysmPlayerCharacter* Player =
		Controller ? Cast<ACataclysmPlayerCharacter>(Controller->GetPawn()) : nullptr;
	return Player && UCataclysmWearing::StandsPastTheThresholdUnmarked(Player->GetEquipment())
		? FString(TEXT("Your Worn Residue is still past the Consumption Threshold. The next item or craft that raises it "
					   "brings the double back."))
		: FString();
}

FString UCataclysmEmpireMapLayout::ScoreText(int32 Score)
{
	return ACataclysmDroppedItem::GoldAmountText(FMath::Max(0, Score));
}

FString UCataclysmEmpireMapLayout::DungeonScoreText(int32 DungeonScore, int32 PlayerScore)
{
	return PlayerScore == INDEX_NONE
		? FString::Printf(TEXT("Dungeon Score %s."), *ScoreText(DungeonScore))
		: FString::Printf(TEXT("Dungeon Score %s; your Power Score %s."), *ScoreText(DungeonScore),
						  *ScoreText(PlayerScore));
}

FString UCataclysmEmpireMapLayout::DungeonScoreLine(const UCataclysmEmpireRun* Run, int32 DungeonId, int32 PlayerScore)
{
	const int32 DungeonScore = UCataclysmEnemyScore::DungeonScoreOf(Run, DungeonId);
	return DungeonScore == INDEX_NONE ? FString() : DungeonScoreText(DungeonScore, PlayerScore);
}

FString UCataclysmEmpireMapLayout::DungeonScoreAndRewardsLine(const UCataclysmEmpireRun* Run, int32 DungeonId,
															   int32 PlayerScore)
{
	const FString Line = DungeonScoreLine(Run, DungeonId, PlayerScore);
	if (Line.IsEmpty())
	{
		return Line;
	}
	const FString Rewards = FCataclysmPowerGapRule::RewardsText(FCataclysmPowerGapRule::RewardsFor(
		UCataclysmEnemyScore::DungeonScoreOf(Run, DungeonId), PlayerScore, Run->DifficultyTier));
	return Rewards.IsEmpty() ? Line : Line + TEXT(" ") + Rewards;
}
