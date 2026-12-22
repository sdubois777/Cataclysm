// Copyright Stephen Dubois. All Rights Reserved.

#include "Player/CataclysmBuildRespec.h"

#include "Empire/CataclysmEmpireRun.h"
#include "Interface/CataclysmEmpireMapLayout.h"
#include "Interface/CataclysmEmpireTreeLayout.h"
#include "Player/CataclysmEmpireTree.h"
#include "Player/CataclysmGameInstance.h"
#include "Player/CataclysmPlayLoopLog.h"
#include "Player/CataclysmPlayerState.h"
#include "Save/CataclysmSaveTriggers.h"
#include "Save/CataclysmSaveWriter.h"

int32 FCataclysmBuildRespec::DaysFor(const ACataclysmPlayerState* State)
{
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(State, /*bStartIfNone*/ false);
	return Run != nullptr ? UCataclysmEmpireTree::RespecDays(Run->Surges != nullptr ? Run->Surges->LethalityRung : 0)
						  : 0;
}

FString FCataclysmBuildRespec::RefusalFor(const ACataclysmPlayerState* State, ECataclysmBuildRespec What)
{
	if (State == nullptr)
	{
		return TEXT("There is no character to respec.");
	}

	// NOT DURING A WALK, the empire upgrade tree's rule (`UCataclysmGameInstance::EmpireTreeChangeRefusal`): nothing
	// resolves while the player is inside a dungeon, so no day can pass there.
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(State, /*bStartIfNone*/ false);
	if (Run != nullptr && Run->IsAWalkUnderWay())
	{
		return TEXT("A respec is done in the capital, not during a walk.");
	}

	const bool bPassives = What == ECataclysmBuildRespec::ClassPassives;
	if (bPassives ? State->GetPassiveAllocation().Nodes.IsEmpty() : State->GetSpentAttributePoints().Total() == 0)
	{
		return bPassives ? TEXT("No passive point is spent, so there is nothing to respec.")
						 : TEXT("No attribute point is spent, so there is nothing to respec.");
	}

	if (Run == nullptr)
	{
		return TEXT("A respec costs days of a run, and no run is being played.");
	}

	return bPassives ? State->RefusalForGivingBackPassivePoints() : FString();
}

bool FCataclysmBuildRespec::Respec(ACataclysmPlayerState* State, ECataclysmBuildRespec What, int32& OutPointsReturned,
								   int32& OutDays, FString& OutReason)
{
	OutPointsReturned = 0;
	OutDays = 0;
	OutReason = RefusalFor(State, What);
	if (!OutReason.IsEmpty())
	{
		return false;
	}

	// THE DAYS FIRST, for the header's reason; THEIR REPORTS KEPT, and the dungeons standing named before them, since a
	// dungeon the days resolve is gone from the run after. Issue #2857.
	UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(State, /*bStartIfNone*/ false);
	const int32 Days = DaysFor(State);
	const int32 DayBefore = Run->Day();
	const TMap<int32, FString> NamesBeforeTheDays = FCataclysmPlayLoopLog::NamesStanding(Run);
	const TArray<FCataclysmDayReport> TheDays = Run->AdvanceDays(Days);
	OutDays = Days;

	const bool bPassives = What == ECataclysmBuildRespec::ClassPassives;
	OutPointsReturned = bPassives ? State->GiveBackPassivePoints() : State->GiveBackAttributePoints();

	// THE PLAY LOOP: the points back and the days they cost, then what those days did, kept for the screen too.
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::BuildRespecLine(
		bPassives ? TEXT("class passives") : TEXT("attribute points"), OutPointsReturned,
		bPassives ? State->PassivePointsUnspent() : State->AttributePointsUnspent(), Days, DayBefore, Run->Day()));
	FCataclysmPlayLoopLog::Say(FCataclysmPlayLoopLog::AwayAccount(DayBefore, Run->Day(), TheDays, NamesBeforeTheDays, Run,
																  TEXT("for the respec")));
	UCataclysmGameInstance::KeepCapitalDays(State, DayBefore, Run->Day(), TheDays, NamesBeforeTheDays, Run);

	// SAVED TOGETHER: one trigger writes the run record, with the days, and then the character record, with the points.
	UCataclysmSaveWriter::NoteTriggerIn(State->GetWorld(), ECataclysmSaveTrigger::BuildRespecced);
	return true;
}

bool FCataclysmRespecButton::Press(ACataclysmPlayerState* State, FString& OutSaid)
{
	const UCataclysmEmpireRun* Run = UCataclysmGameInstance::EmpireRunFor(State, /*bStartIfNone*/ false);
	const int32 Today = Run != nullptr ? Run->Day() : INDEX_NONE;
	if (!bAwaitingTheSecondPress || Today != AskedOnDay)
	{
		// A RESPEC THE RULES REFUSE SAYS SO NOW and asks for no second press.
		AskedOnDay = Today;
		OutSaid = FCataclysmBuildRespec::RefusalFor(State, What);
		bAwaitingTheSecondPress = OutSaid.IsEmpty();
		if (bAwaitingTheSecondPress)
		{
			OutSaid =
				UCataclysmEmpireMapLayout::TimersRunningOutText(Run, FCataclysmBuildRespec::DaysFor(State)).TrimStart();
		}
		return false;
	}

	bAwaitingTheSecondPress = false;
	int32 Returned = 0;
	int32 Days = 0;
	if (!FCataclysmBuildRespec::Respec(State, What, Returned, Days, OutSaid))
	{
		return false;
	}
	OutSaid = UCataclysmGameInstance::CapitalDaysAccountIn(State);
	return true;
}

FText FCataclysmRespecButton::Label(const ACataclysmPlayerState* State) const
{
	return FText::FromString(
		UCataclysmEmpireTreeLayout::RespecLabel(FCataclysmBuildRespec::DaysFor(State), bAwaitingTheSecondPress));
}
