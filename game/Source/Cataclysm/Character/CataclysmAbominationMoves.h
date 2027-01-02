// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/** One movement of the Cursed Abomination: its clip's name, how long it takes, and when its blow lands. */
struct CATACLYSM_API FCataclysmAbominationMove
{
	/** What the Gatekeeper's body does in its place while the Abomination's own files are missing. */
	enum class EStandIn : uint8 { Nothing, Stands, Walks, Sweeps, Slams, Casts, Calls };

	const TCHAR* Name = nullptr;
	float Seconds = 0.0f;
	/** Seconds from its start until the limb arrives; 0 for one that strikes nothing. */
	float BlowSeconds = 0.0f;
	bool bLoops = false;
	/** How far a body at its first size goes in one loop. */
	float GoesCm = 0.0f;
	EStandIn StandIn = EStandIn::Nothing;

	/** What is left of it after its blow. */
	constexpr float AfterTheBlowSeconds() const { return Seconds - BlowSeconds; }
};

/**
 * Every movement of the Cursed Abomination, Death's boss. ONE TABLE FOR BOTH FIGHTS: the lair's
 * (`ACataclysmAbominationCharacter`) and the graveyard's (`ACataclysmGraveGatekeeperCharacter`), so a corrected movement
 * reaches both, and every warning is as long as the movement needs to its blow. The author of the body makes clips of
 * exactly these names and lengths. Right and left are the boss' own.
 */
struct CATACLYSM_API FCataclysmAbominationMoves
{
	using FMove = FCataclysmAbominationMove;
	using EStandIn = FCataclysmAbominationMove::EStandIn;

	static const TCHAR* BodyPath;
	static const TCHAR* ClipFolder;
	/** The corpse it tears out of its shoulder, which flies. */
	static const TCHAR* ThrownPath;
	/** One fallen city's bell, hung on `bell_0` to `bell_9`. */
	static const TCHAR* BellPath;
	static constexpr int32 MostBells = 10;
	/** Its height at its first size, and its narrow core, which alone is stopped by a headstone. */
	static constexpr float HeightCm = 540.0f;
	static constexpr float CoreRadiusCm = 48.0f;
	/** The full form is a quarter larger. */
	static constexpr float FullSize = 1.25f;
	static constexpr float WalksCmPerSecond = 250.0f;
	static constexpr float RunsCmPerSecond = 900.0f;

	// ON ALL ITS ARMS.
	static constexpr FMove CreepStand{TEXT("Creep_Stand"), 4.0f, 0.0f, true, 0.0f, EStandIn::Stands};
	static constexpr FMove CreepWalk{TEXT("Creep_Walk"), 1.6f, 0.0f, true, 400.0f, EStandIn::Walks};
	static constexpr FMove CreepRun{TEXT("Creep_Run"), 0.8f, 0.0f, true, 720.0f, EStandIn::Walks};
	static constexpr FMove CreepSweepRight{TEXT("Creep_Sweep_Right"), 2.4f, 1.5f, false, 0.0f, EStandIn::Sweeps};
	static constexpr FMove CreepSweepLeft{TEXT("Creep_Sweep_Left"), 2.4f, 1.5f, false, 0.0f, EStandIn::Sweeps};
	static constexpr FMove CreepFall{TEXT("Creep_Fall"), 2.6f, 2.0f, false, 0.0f, EStandIn::Slams};
	static constexpr FMove Lie{TEXT("Lie"), 2.5f, 0.0f, true, 0.0f, EStandIn::Stands};
	static constexpr FMove LieGetsUp{TEXT("Lie_GetsUp"), 1.0f};
	static constexpr FMove CreepArmIn{TEXT("Creep_ArmIn"), 2.2f, 1.1f, false, 0.0f, EStandIn::Casts};

	// THE CHEST ALONE, laid over the stand of either posture.
	static constexpr FMove ChestOpens{TEXT("Chest_Opens"), 0.5f};
	static constexpr FMove ChestHeld{TEXT("Chest_Held"), 2.0f, 0.0f, true};
	static constexpr FMove ChestCloses{TEXT("Chest_Closes"), 0.6f};

	// UPRIGHT.
	static constexpr FMove Rises{TEXT("Rises"), 2.0f, 0.0f, false, 0.0f, EStandIn::Calls};
	static constexpr FMove UpStand{TEXT("Up_Stand"), 4.0f, 0.0f, true, 0.0f, EStandIn::Stands};
	/** 4 m a loop since 2027-01-01: at 5 m its legs were nearly split. */
	static constexpr FMove UpWalk{TEXT("Up_Walk"), 2.0f, 0.0f, true, 400.0f, EStandIn::Walks};
	static constexpr FMove UpSweepRight{TEXT("Up_Sweep_Right"), 2.4f, 1.5f, false, 0.0f, EStandIn::Sweeps};
	static constexpr FMove UpSweepLeft{TEXT("Up_Sweep_Left"), 2.4f, 1.5f, false, 0.0f, EStandIn::Sweeps};
	static constexpr FMove UpFall{TEXT("Up_Fall"), 2.6f, 2.0f, false, 0.0f, EStandIn::Slams};
	/** The corpse leaves the hand at `ThrownLeavesAtSeconds` and lands at the blow. */
	static constexpr FMove UpThrow{TEXT("Up_Throw"), 2.0f, 1.1f, false, 0.0f, EStandIn::Casts};
	static constexpr float ThrownLeavesAtSeconds = 0.7f;
	static constexpr FMove UpArmIn{TEXT("Up_ArmIn"), 2.4f, 1.1f, false, 0.0f, EStandIn::Casts};
	static constexpr FMove UpGoesDown{TEXT("Up_GoesDown"), 0.5f};
	static constexpr FMove CreepGoesUp{TEXT("Creep_GoesUp"), 0.8f};
	static constexpr FMove UpBeatsSteps{TEXT("Up_BeatsSteps"), 2.7f, 2.0f, true, 0.0f, EStandIn::Slams};
	static constexpr FMove UpRoars{TEXT("Up_Roars"), 2.9f, 0.0f, false, 0.0f, EStandIn::Calls};

	/** Its first picture is the still heap. */
	static constexpr FMove HeapGetsUp{TEXT("Heap_GetsUp"), 2.0f};
	static constexpr FMove Dies{TEXT("Dies"), 2.0f};

	/** All 26 of them. */
	static TConstArrayView<const FMove*> All();
	static FString ClipPath(const FMove& Move);

	/** The body, what hangs on it and flies out of it, and every clip: what a load asks for and what a test misses by name. */
	static TArray<FString> Files();
};
