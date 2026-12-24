// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * THE TEN BODIES OF AN IMP, made by `tools/models/imp_models.py`: the enemy's (`ACataclysmImpCharacter`) and, white with ash, the
 * player's own (`CataclysmMinionBodiesDemonic.cpp`). All ten stand on one skeleton. Nothing in their files comes from an art pack.
 */
struct FCataclysmImpBodies
{
	static constexpr int32 Count = 10;

	static constexpr const TCHAR* Folder = TEXT("/Game/Models/Imp");
	static constexpr const TCHAR* ClipFolder = TEXT("/Game/Models/Imp/Clips");

	/**
	 * Whether the arm that is too heavy for it is the left one, for `SK_Imp_1` to `SK_Imp_10`: `heavy` in the `imp_pack.json` the
	 * bodies came with. A body plays the movements made for its arm, which are there twice.
	 */
	static constexpr bool bHeavyOnTheLeft[Count] = {true, false, false, true, true, false, false, true, true, false};

	/** Which of the ten the `Number`th imp wears: each in turn. */
	static constexpr int32 BodyFor(int64 Number) { return static_cast<int32>((Number < 0 ? -Number : Number) % Count); }

	static FString MeshPath(int32 Body)
	{
		const FString Name = FString::Printf(TEXT("SK_Imp_%d"), Body + 1);
		return FString::Printf(TEXT("%s/%s.%s"), Folder, *Name, *Name);
	}

	/** A movement as that body plays it, by its name in `imp_movements`, such as `Run`. */
	static FString ClipName(const TCHAR* Movement, int32 Body)
	{
		return FString::Printf(TEXT("Imp_%s_Heavy%s"), Movement, bHeavyOnTheLeft[Body] ? TEXT("L") : TEXT("R"));
	}

	/** Every movement the enemy's Imp plays, by its name in `imp_movements`. */
	static constexpr const TCHAR* Movements[] = {
		TEXT("Wait"),		  TEXT("Run"),		   TEXT("Afraid"),		TEXT("Swipe_1"),	   TEXT("Swipe_2"),		 TEXT("Swipe_3"),
		TEXT("Struck_Front"), TEXT("Struck_Back"), TEXT("Struck_Left"), TEXT("Struck_Right"), TEXT("Stun"),			 TEXT("Stunned"),
		TEXT("Fall"),		  TEXT("Down"),		   TEXT("GetUp"),		TEXT("Death_BurntOut"), TEXT("Death_Thrown"), TEXT("Death_Crawls"),
	};

	/** All ten bodies and their movements for both arms: what is loaded ahead and kept, so that no Imp that comes stops the game. */
	static TArray<FString> Files()
	{
		TArray<FString> All;
		for (int32 Body = 0; Body < Count; ++Body)
		{
			All.Add(MeshPath(Body));
		}
		// THE FIRST TWO BODIES HAVE THEIR HEAVY ARMS ON THE TWO SIDES.
		static_assert(bHeavyOnTheLeft[0] != bHeavyOnTheLeft[1]);
		for (const TCHAR* const Movement : Movements)
		{
			for (int32 Body = 0; Body < 2; ++Body)
			{
				const FString Name = ClipName(Movement, Body);
				All.Add(FString::Printf(TEXT("%s/%s.%s"), ClipFolder, *Name, *Name));
			}
		}
		return All;
	}

	/** When the blow of `Swipe_1`, `_2` and `_3` falls, in seconds: the light hand's, the heavy hand's and both hands'. */
	static constexpr float SwipeBlowSeconds[3] = {0.242f, 0.276f, 0.308f};

	/** How high the tallest of them stands, in cm. */
	static constexpr float TallCm = 112.0f;

	/** How long a change between two of its loops takes. The Voidling's (`ACataclysmVoidlingCharacter::OwnBlendSeconds`). */
	static constexpr float BlendSeconds = 0.14f;

	/** The second of the world in which its glow begins to go out is `FCataclysmMinionBodies::FallsAtNumber`; this is how long it takes. */
	static constexpr const TCHAR* BurnsOutInNumber = TEXT("BurnsOutIn");
};
