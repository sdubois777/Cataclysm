// Copyright Stephen Dubois. All Rights Reserved.

#include "DayClock/CataclysmDayClock.h"

float UCataclysmDayClock::ResolveDaysFor(int32 Floors)
{
	return ResolveBaseDays + FMath::Max(0, Floors) * ResolveFloorRatio;
}

float UCataclysmDayClock::WholeDays(float Days)
{
	// `RoundToFloat` IS THE FLOOR OF THE FIGURE PLUS A HALF, so 6.5 is 7 and 6.4 is 6.
	return FMath::RoundToFloat(FMath::Max(0.0f, Days));
}

int32 UCataclysmDayClock::DeathDayCostFor(int32 LethalityRung)
{
	switch (LethalityRung)
	{
	case 1:		return DeathDayCostHardcore;
	case 2:		return DeathDayCostHeretic;
	default:	return DeathDayCostStandard;
	}
}

bool UCataclysmDayClock::AddDungeon(int32 DungeonId, int32 Floors)
{
	if (FindTimer(DungeonId) != nullptr)
	{
		// A SECOND TIMER FOR ONE DUNGEON WOULD BITE THE SAME CITY TWICE. Refusing
		// is the honest answer; nothing here is in a position to decide which of
		// the two the caller meant.
		return false;
	}

	FCataclysmDungeonTimer Timer;
	Timer.DungeonId = DungeonId;
	Timer.Floors = FMath::Max(1, Floors);
	Timer.ResolveDays = ResolveDaysFor(Timer.Floors);
	Timer.DaysUntilResolve = Timer.ResolveDays;

	Timers.Add(Timer);
	return true;
}

bool UCataclysmDayClock::SetResolveDays(int32 DungeonId, float Days)
{
	if (Days < 0.0f)
	{
		// A DUNGEON THAT RESOLVES BEFORE IT EXISTS IS NOT A SHORTER TIMER. It is
		// a mistake somewhere above, and refusing says so where accepting would
		// bite a city on the day the dungeon arrived.
		return false;
	}

	FCataclysmDungeonTimer* Timer = Timers.FindByPredicate(
		[DungeonId](const FCataclysmDungeonTimer& Candidate)
		{
			return Candidate.DungeonId == DungeonId;
		});

	if (Timer == nullptr)
	{
		return false;
	}

	// BOTH, AND NOT ONLY THE ONE COUNTING DOWN. See the header: a dungeon that
	// resolved and then refilled to a different figure than it started with
	// would behave as two different dungeons under one number.
	Timer->ResolveDays = Days;
	Timer->DaysUntilResolve = Days;

	return true;
}

bool UCataclysmDayClock::SetFloors(int32 DungeonId, int32 Floors)
{
	FCataclysmDungeonTimer* Timer = Timers.FindByPredicate(
		[DungeonId](const FCataclysmDungeonTimer& Candidate)
		{
			return Candidate.DungeonId == DungeonId;
		});

	if (Timer == nullptr)
	{
		return false;
	}

	// THE FLOORS AND NOT THE TIMER. See the header.
	Timer->Floors = FMath::Max(1, Floors);

	return true;
}

bool UCataclysmDayClock::ChangeDepth(int32 DungeonId, int32 Floors)
{
	FCataclysmDungeonTimer* Timer = Timers.FindByPredicate(
		[DungeonId](const FCataclysmDungeonTimer& Candidate)
		{
			return Candidate.DungeonId == DungeonId;
		});

	if (Timer == nullptr)
	{
		return false;
	}

	const float Before = Timer->ResolveDays;
	const float After = FMath::Max(1.0f, WholeDays(Before * ResolveDaysFor(FMath::Max(1, Floors)) / ResolveDaysFor(Timer->Floors)));

	// THE SHARE LEFT COUNTS THE TREE'S DAYS ON TOP, which no depth changes: while they keep a dungeon standing its own
	// figure is at nought or below, and that is not run out. One that has run out stays so.
	const float OnTop = ResolveBonusDaysFor(DungeonId);
	if (Timer->DaysUntilResolve + OnTop > 0.0f)
	{
		const float Left = (Timer->DaysUntilResolve + OnTop) * (After + OnTop) / (Before + OnTop) - OnTop;
		Timer->DaysUntilResolve = FMath::Max(FMath::CeilToFloat(1.0f - OnTop), FMath::RoundToFloat(Left));
	}
	Timer->ResolveDays = After;
	Timer->Floors = FMath::Max(1, Floors);

	return true;
}

const FCataclysmDungeonTimer* UCataclysmDayClock::FindTimer(int32 DungeonId) const
{
	return Timers.FindByPredicate(
		[DungeonId](const FCataclysmDungeonTimer& Timer)
		{
			return Timer.DungeonId == DungeonId;
		});
}

float UCataclysmDayClock::DaysUntilResolveFor(int32 DungeonId) const
{
	const FCataclysmDungeonTimer* Timer = FindTimer(DungeonId);
	return Timer ? Timer->DaysUntilResolve + ResolveBonusDaysFor(DungeonId) : -1.0f;
}

float UCataclysmDayClock::ResolveBonusDaysFor(int32 DungeonId) const
{
	return ResolveBonusDays ? ResolveBonusDays(DungeonId) : 0.0f;
}

void UCataclysmDayClock::EnterDungeon(int32 DungeonId)
{
	CurrentDungeonId = DungeonId;
}

void UCataclysmDayClock::LeaveDungeon()
{
	CurrentDungeonId = INDEX_NONE;
}

TArray<int32> UCataclysmDayClock::AdvanceDay()
{
	TArray<int32> Resolved;

	++Day;

	// TWO PASSES, WHICH IS WHAT THE MODEL DOES AND IS NOT AN ACCIDENT OF STYLE.
	// `Simulation.step` moves every timer and only then looks at which reached
	// zero. Doing both in one pass would resolve a dungeon while later dungeons
	// in the list had not yet had today taken off them, which matters the moment
	// a resolve does anything to anything else.
	for (FCataclysmDungeonTimer& Timer : Timers)
	{
		const bool bInside = CurrentDungeonId != INDEX_NONE
			&& Timer.DungeonId == CurrentDungeonId;

		if (bInside && !bTimerTicksWhileRunning)
		{
			continue;
		}

		Timer.DaysUntilResolve -= 1.0f;
	}

	for (FCataclysmDungeonTimer& Timer : Timers)
	{
		// WITH THE EMPIRE UPGRADE TREE'S DAYS, which are not in the timer. A respec that takes them away resolves a
		// timer whose own days have already run out on the next day passed. Issue #2741 slice 3a.
		if (Timer.DaysUntilResolve + ResolveBonusDaysFor(Timer.DungeonId) > 0.0f)
		{
			continue;
		}

		++Timer.TimesResolved;
		Resolved.Add(Timer.DungeonId);

		// ITS TIMER IS FULL AGAIN, WHATEVER KIND OF DUNGEON IT IS. Whether the
		// dungeon then stays is not decided here: `UCataclysmEmpireRun::
		// ResolveDungeon` removes an ordinary dungeon after it hits its city,
		// timer and all, and leaves a Quest dungeon and a Dungeon City with the
		// timer this line refilled. See `bDungeonPersistsAfterResolve`.
		Timer.DaysUntilResolve = Timer.ResolveDays;
	}

	// REMOVED ONLY IF THE RULE SAYS SO. The branch is here rather than left out
	// because the constant it reads is one of the ones the port test compares,
	// and a constant nothing reads is a constant that can be changed with no
	// effect and no warning.
	if (!bDungeonPersistsAfterResolve)
	{
		Timers.RemoveAll([&Resolved](const FCataclysmDungeonTimer& Timer)
		{
			return Resolved.Contains(Timer.DungeonId);
		});
	}

	return Resolved;
}

TArray<int32> UCataclysmDayClock::AdvanceDays(int32 Days)
{
	TArray<int32> Resolved;

	for (int32 Passed = 0; Passed < Days; ++Passed)
	{
		Resolved.Append(AdvanceDay());
	}

	return Resolved;
}

bool UCataclysmDayClock::TakeAWholeDay(float Days)
{
	// NOTHING, RATHER THAN WINDING THE CLOCK BACK. A caller with no rate to
	// spend should pass zero; a negative number can only be a mistake, and
	// letting it subtract would give a player back days already spent.
	if (Days > 0.0f)
	{
		PartialDay += Days;
	}

	if (PartialDay < 1.0f)
	{
		return false;
	}

	PartialDay -= 1.0f;
	return true;
}
