// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Character/CataclysmGraveRisenCharacter.h"
#include "CataclysmCryptSkeletonCharacter.generated.h"

/**
 * One of the swarm that climbs out of a pit of Cryptquake: "spawning skeletal swarms from below".
 *
 * THE BODY AND THE BLOW OF A RISEN OF THE DEATH ARENA, which is the game's one enemy that climbs out of the earth as the
 * dead do, until Death has creatures of its own. BUT WEAK AND MANY: its health and its hit are an Imp's on the same floor,
 * the least any creature has, and it is Common. It is one of the floor's creatures and pays as one, which a Risen is not.
 *
 * NO ARCHETYPE ROW, as a Risen has none: it is raised by a rule, and those are not kept in a save.
 */
UCLASS()
class CATACLYSM_API ACataclysmCryptSkeletonCharacter : public ACataclysmGraveRisenCharacter
{
	GENERATED_BODY()

public:
	virtual FName FiguresRow() const override { return TEXT("Imp"); }
	virtual FString NameInsteadOfItsRow() const override { return TEXT("Skeleton"); }

	/** What it is seen with, to be loaded before the first pit opens. */
	static TArray<FString> WhatItAppearsWith();
};
