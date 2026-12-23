// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "Misc/AutomationTest.h"

#if WITH_AUTOMATION_TESTS

#include "Dungeon/CataclysmDungeonGameMode.h"
#include "Engine/World.h"
#include "Player/CataclysmGameInstance.h"
#include "Tests/CataclysmTestWorld.h"

/** A world whose game mode is the dungeon's, which is where The Maw's hunger takes Fervour. */
namespace CataclysmMawTestWorld
{
	/** Make `World` a dungeon, as the engine does when it opens one: the game mode's class is an option of the address. */
	inline bool MakeItADungeon(UWorld* World)
	{
		World->SetGameInstance(NewObject<UCataclysmGameInstance>());
		FURL Url;
		Url.AddOption(TEXT("game=/Script/Cataclysm.CataclysmDungeonGameMode"));
		World->SetGameMode(Url);
		return World->GetAuthGameMode<ACataclysmDungeonGameMode>() != nullptr;
	}
}

#endif // WITH_AUTOMATION_TESTS
