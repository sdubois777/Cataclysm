// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "CataclysmKeptCampaign.generated.h"

class UCataclysmGameInstance;

/**
 * THE CHARACTER'S CAMPAIGN, KEPT AS IT IS WHILE SOMETHING ELSE IS PLAYED IN THIS LEVEL: a boss fought for practice, say,
 * whose rewards and losses must not reach the save.
 *
 * `Keep` writes the character and its run to disk, and this level then saves nothing more. The caller begins whatever run
 * it wants on the game instance (`UCataclysmGameInstance::EmpireRun`) and plays it in memory. `GiveBack` loads the
 * character again from those two records, as the select screen's Continue does, and its own run comes back with it.
 *
 * IT LASTS AS LONG AS ITS LEVEL, SO EVERY WAY OUT OF THE LEVEL ENDS IT, not `GiveBack` alone: the front end, another
 * character continued or made, a level opened from the console. What the game instance holds outlives a level, so what
 * was played is let go of as the level ends (`Deinitialize`). And the next level saves what it loads or makes, because
 * each level's writer begins a run of its own at its start (`ACataclysmGameMode::BeginSavingThisRun`).
 *
 * A QUIT OR A CRASH leaves the two records as `Keep` wrote them.
 *
 * IT KNOWS NOTHING OF WHAT IS PLAYED, so any command that must not touch the campaign can use it.
 */
UCLASS()
class CATACLYSM_API UCataclysmKeptCampaign : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The one of the object's world, or null for an object with no world. */
	static UCataclysmKeptCampaign* In(const UObject* WorldContext);

	/** Whether a campaign is kept in the object's world, so that nothing played there is saved. */
	static bool IsKeptIn(const UObject* WorldContext);

	/**
	 * Write the character and its run to disk before this returns, and save nothing more in this level. A walk under way is
	 * written whole, with its floor, so that it goes on from where it was (`UCataclysmSaveWriter::HandOver`).
	 *
	 * CALL IT BEFORE ANYTHING IS CHANGED. While a campaign is kept already it answers true and writes nothing, since what
	 * the level holds then is not the campaign.
	 *
	 * @return whether both records are on disk. False leaves everything as it was, and the level goes on saving.
	 */
	bool Keep();

	/**
	 * Load the kept character again in the level it was in: the dungeon level when it was in a walk, the capital otherwise.
	 *
	 * @return whether the level was asked for. False, with nothing done, when no campaign is kept.
	 */
	bool GiveBack();

	/** The level `GiveBack` asked for, for tests, which cannot travel; empty until it did. */
	FString LevelAskedFor() const { return LevelAsked; }

protected:
	virtual void Deinitialize() override;

private:
	/** The character whose two records `Keep` wrote; invalid while no campaign is kept. */
	FGuid CharacterId;

	/** Whether those records hold a walk under way, which only the dungeon level can load. */
	bool bInAWalk = false;

	/** The game instance `Keep` was asked in, for the level's end, when the world may have let go of its own. */
	TWeakObjectPtr<UCataclysmGameInstance> Instance;

	/** The game instance's count of the gold its walk had picked up (`GoldPickedUpThisWalk`), put back at the level's end. */
	int64 GoldPickedUpBefore = 0;

	FString LevelAsked;
};
