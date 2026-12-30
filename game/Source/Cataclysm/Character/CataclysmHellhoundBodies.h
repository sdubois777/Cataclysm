// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * THE FOUR BODIES OF A HELLHOUND, made by `tools/models/hound_models.py` and brought in by `hound_import.py`: a starved one, a heavy
 * one, one with a ram's horns and a long one. Nothing in their files comes from an art pack.
 *
 * All four stand on one skeleton, but their bones are not of one length: EACH PLAYS ITS OWN MOVEMENTS, which are there four times.
 */
struct FCataclysmHellhoundBodies
{
	static constexpr int32 Count = 4;

	static constexpr const TCHAR* Folder = TEXT("/Game/Models/Hellhound");
	static constexpr const TCHAR* ClipFolder = TEXT("/Game/Models/Hellhound/Clips");
	static constexpr const TCHAR* Kinds[Count] = {TEXT("Starved"), TEXT("Heavy"), TEXT("Ram"), TEXT("Long")};

	/** Which of the four the `Number`th hound wears: each in turn. */
	static constexpr int32 BodyFor(int64 Number) { return static_cast<int32>((Number < 0 ? -Number : Number) % Count); }

	static FString MeshPath(int32 Body)
	{
		const FString Name = FString::Printf(TEXT("SK_Hound_%s"), Kinds[Body]);
		return FString::Printf(TEXT("%s/%s.%s"), Folder, *Name, *Name);
	}

	/** A movement as that body plays it, by its name in `hound_clips.py`, such as `Run`. */
	static FString ClipName(const TCHAR* Movement, int32 Body)
	{
		return FString::Printf(TEXT("Hound_%s_%s"), Kinds[Body], Movement);
	}

	/** Every movement there is, by its name in `hound_clips.py`. */
	static constexpr const TCHAR* Movements[] = {
		TEXT("Wait"),		  TEXT("Prowl"),	   TEXT("Notices"),		 TEXT("Run"),		   TEXT("Afraid"),
		TEXT("Bite_Left"),	  TEXT("Bite_Right"),  TEXT("Rush_WindUp"),	 TEXT("Rush"),		   TEXT("Rush_End"),
		TEXT("Struck_Front"), TEXT("Struck_Back"), TEXT("Struck_Left"),	 TEXT("Struck_Right"), TEXT("Stun"),
		TEXT("Stunned"),	  TEXT("Fall"),		   TEXT("Down"),		 TEXT("GetUp"),		   TEXT("Death_GoesOn"),
		TEXT("Death_Thrown"), TEXT("Death_BurnsOut"),
	};

	/** All four bodies and their movements: what is loaded ahead and kept, so that no hound that comes stops the game. */
	static TArray<FString> Files()
	{
		TArray<FString> All;
		for (int32 Body = 0; Body < Count; ++Body)
		{
			All.Add(MeshPath(Body));
			for (const TCHAR* const Movement : Movements)
			{
				const FString Name = ClipName(Movement, Body);
				All.Add(FString::Printf(TEXT("%s/%s.%s"), ClipFolder, *Name, *Name));
			}
		}
		return All;
	}

	/** The speeds the three gaits were made for, in cm a second: at these, played at a rate of 1, a paw that carries stays in its place. */
	static constexpr float ProwlCmPerSecond = 200.0f;
	static constexpr float RunCmPerSecond = 750.0f;
	static constexpr float RushCmPerSecond = 1000.0f / 0.7f;

	/** A round of the gallop, and of the charge. */
	static constexpr float RunSeconds = 0.42f;
	static constexpr float RushSeconds = 0.35f;

	/** When the teeth meet in `Bite_Left` and `Bite_Right`, and how long either is. */
	static constexpr float BiteMeetsSeconds = 0.30f;
	static constexpr float BiteSeconds = 0.90f;

	/** `Notices`: so long it stands and freezes, and so long until it is in the gallop, where `Run` begins. */
	static constexpr float NoticesStandsSeconds = 0.14f;
	static constexpr float NoticesSeconds = 0.40f;

	/** In how many seconds the glow of a dead one goes out, with `Death_BurnsOut` and with the other two. */
	static constexpr float BurnsOutInSeconds = 1.6f;
	static constexpr float GoesDarkInSeconds = 1.2f;

	/** The number of its material that makes coals and eyes brighter. */
	static constexpr const TCHAR* GlowNumber = TEXT("GlowStrength");

	/** The height of all four for the health bar, in cm: it hangs `UCataclysmCombatOverlay::AnchorMarginCm` above it, 1.60 m over the floor. The tallest
	 *  stands 133 cm high. */
	static constexpr float TallCm = 130.0f;

	/**
	 * How far back the body is set, in cm. It is far longer than its capsule is wide: standing over the capsule's middle its head would
	 * go through whom it bites. This way the teeth meet 69 to 84 cm ahead of the middle and the target stands at most 90 cm away. The
	 * hound then turns over its forepaws.
	 */
	static constexpr float SetBackCm = 40.0f;

	/** How long a change between two of its loops takes. The Imps' (`FCataclysmImpBodies::BlendSeconds`). */
	static constexpr float BlendSeconds = 0.14f;
};
