// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Empire/CataclysmDungeonKind.h"
#include "Empire/CataclysmRoster.h"
#include "Misc/Optional.h"

class UCataclysmEmpireRun;
class UWorld;

/**
 * `Cataclysm.OpenDungeon`: one console line that puts the player in a dungeon of a named Cataclysm at a named difficulty
 * tier. For playing and checking one Cataclysm's creatures and floor modifiers.
 *
 * WHY IT EXISTS. A run faces the Cataclysms its character's seed draws, the built ones first (`UCataclysmRoster::
 * Built`), so nobody meets a Cataclysm while it is being built: with four built, no run below difficulty tier 5 can
 * draw a fifth. `Cataclysm.EmpireBegin` chooses a tier and not a Cataclysm, and `Cataclysm.EnterDungeon` enters a
 * dungeon already on the map by its number.
 *
 * WHAT IT DOES. It begins a fresh empire run that faces that one Cataclysm (`UCataclysmGameInstance::
 * BeginEmpireRunFacing`) and then does what a Walk button does (`FCataclysmWalkFromTheScreen::Walk`). So the dungeon is
 * one the game made in the ordinary way, with its tier's modifiers, its own floors and its own creatures; and the line
 * works in the capital, where a Walk travels, as well as in a dungeon level.
 *
 * NEVER A BOSS'S DUNGEON: a fresh run has none, since a boss's has to be earned.
 *
 * WHAT IT COSTS. The run in progress is thrown away, and the next save holds the fresh one. So while a run is in
 * progress the line must hold the word `yes`: without it nothing changes, and the answer says which run would go. The
 * character is the one being played, and keeps what it earns.
 *
 * NOT WHILE A WALK IS UNDER WAY. There is no leaving a dungeon early (issue #2733 slice 3, ruled 2026-11-17), so it is
 * refused in the words every other way out of a walk is.
 */
struct CATACLYSM_API FCataclysmOpenDungeon
{
	/** What one line asks for. */
	struct FRequest
	{
		/** Whose dungeon. */
		ECataclysmType Cataclysm = ECataclysmType::None;

		/** The run's difficulty tier, 1 to 8. 0 is "nobody said", which takes the tier the game is being played at. */
		int32 Tier = 0;

		/** The run's seed, so a floor can be opened again. Unset takes one from the clock. */
		TOptional<int32> Seed;

		/** The line holds the word `yes`: the run in progress may be thrown away. */
		bool bMayThrowTheRunAway = false;
	};

	/** How the line is written, with every Cataclysm's name: what a line that is not understood is answered with. */
	static FString UsageText();

	/**
	 * Read a line's words: the Cataclysm's name first, in either case, then in any order a tier, a seed (the second
	 * number) and `yes`.
	 *
	 * @return why the line was refused, or empty when `Out` holds what it asks for. A word that is none of these is
	 *         refused and not skipped, and so is a tier outside 1 to 8.
	 */
	static FString Read(const TArray<FString>& Words, FRequest& Out);

	/**
	 * Which of a fresh run's dungeons to walk: the shallowest ordinary one, whatever its sub-type, since every dungeon a
	 * surge makes has one; and when no ordinary one stands, the shallowest of any kind. `INDEX_NONE` when nothing stands.
	 * With `bNoHorde` a Horde dungeon is passed over, whose waves are fought in one open room.
	 */
	static int32 DungeonToWalk(const UCataclysmEmpireRun& Run, bool bNoHorde = false);

	/** The whole command: read the line, begin the run, and walk the dungeon. Answers what to print, whatever happened. */
	static FString Open(UWorld* World, const TArray<FString>& Words)
	{
		return OpenAs(World, Words, ECataclysmDungeonPlace::Carved);
	}

	/**
	 * `Cataclysm.VoidTown [tier] [seed] yes` and `Cataclysm.WarField [tier] [seed] yes`: the same for the Void or for War, and
	 * every floor of the dungeon it walks is that place (`FCataclysmDungeon::Place`), with the creatures and the loot any
	 * dungeon of that Cataclysm has. Neither place is finished and no other dungeon uses one (2026-12-23).
	 */
	static FString OpenAPlace(UWorld* World, ECataclysmDungeonPlace Place, const TArray<FString>& Words);

	/**
	 * `Cataclysm.SiegeCommander [tier] [seed] yes`: the Siege Commander at once. War's Quest dungeon begun on its last
	 * floor, which is his: `OpenTheSiege` on floor 8.
	 */
	static FString OpenTheSiegeCommander(UWorld* World, const TArray<FString>& Words);

	/** How such a line is written: what one that is not understood is answered with. */
	static FString PlaceUsageText(ECataclysmDungeonPlace Place);

	/**
	 * `Cataclysm.WarSiege <floor 1 to 8> [tier] [seed] yes`: War's Quest dungeon, begun on that floor. Everything else is as above.
	 */
	static FString OpenTheSiege(UWorld* World, const TArray<FString>& Words);

	/** How that line is written. */
	static FString SiegeUsageText();

private:
	static FString OpenAs(UWorld* World, const TArray<FString>& Words, ECataclysmDungeonPlace Place, int32 SiegeFloor = 0);
};
