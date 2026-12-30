// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTimedClock.h"

#include "Empire/CataclysmSurge.h"
#include "Items/CataclysmDroppedItem.h"

int32 FCataclysmTimedClock::LastBossItems(int32 Floors)
{
	int32 AtTheBest = 0;
	int32 OneRungBelow = 0;
	UCataclysmDropSpawner::GuaranteedBossDrops(Floors, /*bLastFloor=*/true, AtTheBest, OneRungBelow);
	return AtTheBest + OneRungBelow;
}

int32 FCataclysmTimedClock::ItemsWithLeft(int32 Items, float Share)
{
	for (const FLootStep& Step : LootSteps)
	{
		if (Share >= Step.ShareLeft)
		{
			return FMath::CeilToInt(static_cast<float>(Items) * Step.Times);
		}
	}
	return Items;
}

FString FCataclysmTimedClock::LootLine(int32 Items)
{
	return FString::Printf(TEXT("Last boss: at least %d items"), Items);
}

float FCataclysmTimedClock::SecondsAFloor(int32 DifficultyTier)
{
	return FloorSecondsByTier[FMath::Clamp(DifficultyTier, 1, static_cast<int32>(UE_ARRAY_COUNT(FloorSecondsByTier))) - 1];
}

bool FCataclysmTimedClock::HasOne(const FCataclysmDungeon& Dungeon)
{
	return Dungeon.SubType == ECataclysmDungeonSubType::Timed && Dungeon.Type != ECataclysmDungeonType::Cataclysm;
}

void FCataclysmTimedClock::Begin()
{
	Restore(/*bWasRunning=*/true, 0.0f, 0.0f);
}

void FCataclysmTimedClock::Stop()
{
	bRunning = false;
}

void FCataclysmTimedClock::ReachFloor(int32 DifficultyTier, bool bFirstFloor, bool bLastFloor)
{
	if (bRunning)
	{
		const float Gives = SecondsAFloor(DifficultyTier) * (bFirstFloor && DifficultyTier <= 1 ? TimesOnTheFirstFloorOfTierOne : 1.0f)
			+ (bLastFloor ? SecondsMoreOnTheLastFloor : 0.0f);
		Left += Gives;
		Given += Gives;
	}
}

void FCataclysmTimedClock::NoteKill()
{
	if (bRunning)
	{
		Left += SecondsAKill;
		Given += SecondsAKill;
	}
}

bool FCataclysmTimedClock::Step(float Seconds)
{
	if (!bRunning)
	{
		return false;
	}
	Left = FMath::Max(0.0f, Left - FMath::Max(0.0f, Seconds));
	return Left <= 0.0f;
}

void FCataclysmTimedClock::Restore(bool bWasRunning, float LeftThen, float GivenThen)
{
	bRunning = bWasRunning;
	Left = FMath::Max(0.0f, LeftThen);
	Given = FMath::Max(Left, GivenThen);
}

FString FCataclysmTimedClock::Shown(float Seconds)
{
	const int32 Whole = FMath::Max(0, FMath::CeilToInt(Seconds));
	return FString::Printf(TEXT("%d:%02d"), Whole / 60, Whole % 60);
}
