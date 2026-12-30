// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "AbilitySystem/CataclysmModelLook.h"

class ACataclysmPlayerCharacter;

/**
 * THE PICTURE RUN FOR LOOKS MADE OF MODELS. DEVELOPMENT ONLY. `-CataclysmModelLooks=<folder> -CataclysmLooksOf=<name>` shows what the list
 * of that name says in a dungeon room at the game's own camera, among three enemies and a follower and before an enemy's warning, on four
 * floors one after another, saves a picture of every second frame and quits. `tools/model_look_shots.py` starts it and reads the pictures.
 * Written 2026-12-23 for the Void's forms, because black is hard to see on a dark floor, and shared with Death's signs the same day.
 *
 * A DAMAGE TYPE GIVES ITS OWN LIST in a file of its own, as `CataclysmVoidFormShots.cpp` does, and nothing here names one.
 *
 * THE FOUR FLOORS: the dungeon's as it is today, a light one, a dark stone and a nearly black one that mirrors. Everything is played once
 * unseen first, so that its shaders are compiled. At the end it measures the graphics card with nothing, and with what the list costs most,
 * and then the game thread as one strike shows itself on twelve enemies in one frame, five times.
 *
 * THE CLOCK GOES A SIXTIETH OF A SECOND A FRAME, however long a picture takes to save. It has no automated test: it is a camera, and its
 * pictures are its check.
 */
namespace CataclysmModelLookShots
{
	/** RIGHT IN THE PICTURE IS +Y, AND UP IS +X. In cm from the middle of the room, where the player stands. */
	inline const FVector2D EnemiesAt[] = {FVector2D(170.0, 190.0), FVector2D(170.0, -210.0), FVector2D(-120.0, 280.0)};
	inline const FVector2D FollowerAt(-150.0, -170.0);
	inline const FVector2D WarningAt(230.0, 0.0);
	inline constexpr float WarningRadiusCm = 300.0f;

	/** The room as a list sees it. */
	struct FStage
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<ACataclysmPlayerCharacter> Player;
		/** The three enemies in the order of `EnemiesAt`, then the follower. */
		TArray<TWeakObjectPtr<AActor>> Staged;
		FVector Middle = FVector::ZeroVector;
		const TCHAR* Floor = TEXT("");
		/** False while everything is played once unseen. */
		bool bFilming = false;

		FVector Spot(const FVector2D& Where, float UpCm = 0.0f) const { return Middle + FVector(Where, UpCm); }

		/** Says where on the picture something stands, for the tool that measures how much of that place changed. */
		void SayWhere(const TCHAR* Name, const FVector& Low, const FVector& High) const;

		/** Says so when a look could not be shown. */
		void Expect(const ACataclysmModelLook* Shown, const TCHAR* What) const;
	};

	struct FMoment
	{
		/** From the beginning of the scene. The enemies' warning lies there from the first moment to the last. */
		float AtSeconds = 0.0f;
		void (*Show)(FStage& Stage) = nullptr;
	};

	struct FList
	{
		/** After `-CataclysmLooksOf=`, and in `KINDS` of the tool. */
		const TCHAR* Name = nullptr;
		/** What is loaded before anything is filmed. */
		TArray<FString> (*Files)() = nullptr;
		TConstArrayView<FMoment> Moments;
		/** How long the scene takes, a whole number of tenths. */
		float Seconds = 8.0f;
		/** What the costliest skill would show, and in a few words what that is. */
		void (*Costliest)(FStage& Stage) = nullptr;
		const TCHAR* CostliestIs = TEXT("");
		/** What one enemy wears of the skill that strikes many, and what that is. Shown on twelve in one frame and timed. */
		ACataclysmModelLook* (*OnOneBody)(FStage& Stage, AActor& Body) = nullptr;
		const TCHAR* OnOneBodyIs = TEXT("");
		/** Which creature stands at each place of `EnemiesAt`, for looks that must be seen on a dark body too. Without it all three are Imps. */
		UClass* (*WhoStandsAt)(int32 Which) = nullptr;
		/**
		 * TO JUDGE THE LOOKS THEMSELVES (the coordinator, 2026-12-23): one floor instead of five, the dungeon's own stone in the light chosen for the
		 * dungeons that day, dark grey bodies, and no warning on the floor.
		 */
		bool bInTheDungeonsLight = false;
	};

	/** Adds a list as the program starts: one `const FAdds` in the list's own file. */
	struct FAdds
	{
		explicit FAdds(const FList& List);
	};
}

#endif // !UE_BUILD_SHIPPING
