// Copyright Stephen Dubois. All Rights Reserved.

#include "Character/CataclysmAbominationMoves.h"

const TCHAR* FCataclysmAbominationMoves::BodyPath = TEXT("/Game/Creatures/Abomination/SK_Abomination.SK_Abomination");
const TCHAR* FCataclysmAbominationMoves::ClipFolder = TEXT("/Game/Creatures/Abomination/Clips");
const TCHAR* FCataclysmAbominationMoves::ThrownPath =
	TEXT("/Game/Creatures/Abomination/SM_Abomination_Thrown.SM_Abomination_Thrown");
const TCHAR* FCataclysmAbominationMoves::BellPath = TEXT("/Game/Creatures/Abomination/SM_Abomination_Bell.SM_Abomination_Bell");

TConstArrayView<const FCataclysmAbominationMove*> FCataclysmAbominationMoves::All()
{
	static const FMove* const Every[] = {
		&CreepStand, &CreepWalk, &CreepRun, &CreepSweepRight, &CreepSweepLeft, &CreepFall, &Lie, &LieGetsUp,
		&ChestOpens, &ChestHeld, &ChestCloses, &CreepArmIn, &Rises, &UpStand, &UpWalk, &UpSweepRight, &UpSweepLeft, &UpFall,
		&UpThrow, &UpArmIn, &UpGoesDown, &CreepGoesUp, &UpBeatsSteps, &UpRoars, &HeapGetsUp, &Dies};
	return Every;
}

FString FCataclysmAbominationMoves::ClipPath(const FMove& Move)
{
	return FString::Printf(TEXT("%s/%s.%s"), ClipFolder, Move.Name, Move.Name);
}

TArray<FString> FCataclysmAbominationMoves::Files()
{
	TArray<FString> Out = {BodyPath, ThrownPath, BellPath};
	for (const FMove* Move : All())
	{
		Out.Add(ClipPath(*Move));
	}
	return Out;
}
