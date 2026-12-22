// Copyright Stephen Dubois. All Rights Reserved.

#include "Dungeon/CataclysmTimedClock.h"

#include "Empire/CataclysmSurge.h"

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
		const float Gives = SecondsAFloor(DifficultyTier) * (bFirstFloor ? TimesOnTheFirstFloor : 1.0f)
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

FString FCataclysmTimedClock::HowItWorks(int32 DifficultyTier)
{
	static_assert(TimesOnTheFirstFloor == 2.0f, "The entry text says that the first floor gives twice a floor's seconds");
	return FString::Printf(
		TEXT("Timed: a clock runs from the first floor on. Each floor gives %s, the first one twice that, the last one %s "
			 "more. Each enemy killed by you or by anything of yours gives %.0f second; one that gives no loot and no "
			 "experience, raised or summoned, gives none. What is left carries over to the next floor, without limit. At "
			 "0:00 you die, at the cost of any death here. The clock stops when the last floor's boss dies. It stands still "
			 "while the game is paused, as every menu pauses it, but runs under the floor map and while a floor object "
			 "offers you a choice. The time left is saved with the game."),
		*Shown(SecondsAFloor(DifficultyTier)), *Shown(SecondsMoreOnTheLastFloor), SecondsAKill);
}
