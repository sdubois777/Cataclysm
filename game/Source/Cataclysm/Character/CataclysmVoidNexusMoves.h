// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

/**
 * THE VOID NEXUS'S OWN BODY AND ITS MOVEMENTS: where the files lie, what each movement is called, how long it is and when its blow lands.
 *
 * The body is shape B, approved by the project owner on 2026-12-23 ("Yes, both"), and is made by the scripts in `tools/models/void_nexus/`;
 * `tools/models/void_nexus_import.py` brings it into `/Game/Creatures/VoidNexus`. THE LENGTHS AND THE BLOWS ARE THOSE OF `nexus_moves.py`, and
 * `tools/tests/test_the_void_nexus_body.py` fails when the two differ. THE BLOWS ARE THE FIGHT'S WARNINGS (`FCataclysmVoidNexusFight`), so every
 * movement plays at its own speed: Smash 1.1 s, every third all round 1.6 s, Black Shot 1.0 s, Erase 1.5 s, Devour's drag 2 s.
 *
 * Where these files are not there the Nexus wears the bought golem as before (`ACataclysmVoidNexusCharacter::ResolveBody`).
 */
struct FCataclysmVoidNexusMoves
{
	struct FMove
	{
		const TCHAR* Name;
		float Seconds;
		/** When its blow lands, from its beginning. Nought for a movement without one. */
		float BlowSeconds;
	};

	static constexpr const TCHAR* BodyPath = TEXT("/Game/Creatures/VoidNexus/SK_VoidNexus.SK_VoidNexus");
	static constexpr const TCHAR* ClipFolder = TEXT("/Game/Creatures/VoidNexus/Clips");

	/** MADE AT ITS FULL SIZE, 7.2 m with its tentacles, and the Cataclysm Boss rung grows a body 2.48832 times. */
	static constexpr float MeshScale = 1.0f / 2.48832f;

	static constexpr FMove Idle{TEXT("Idle"), 5.0f, 0.0f};
	static constexpr FMove TurnLeft{TEXT("Turn_Left"), 1.0f, 0.0f};
	static constexpr FMove TurnRight{TEXT("Turn_Right"), 1.0f, 0.0f};
	/**
	 * ONE ROUND OF A TURNING MOVEMENT IS SO MANY DEGREES TURNED, and not a time: its hands and tentacles hold the floor while the body turns over them,
	 * so it is played as fast as the body turns and stands still when that does (`A_ROUND` in `tools/models/void_nexus/nexus_rig.py`).
	 */
	static constexpr float TurnRoundDegrees = 36.0f;

	static constexpr FMove Wake{TEXT("Wake"), 2.0f, 0.0f};
	static constexpr FMove Smash{TEXT("Smash"), 2.2f, 1.1f};
	static constexpr FMove SmashRound{TEXT("Smash_Round"), 2.8f, 1.6f};
	static constexpr FMove Shot{TEXT("Shot"), 1.9f, 1.0f};
	static constexpr FMove Erase{TEXT("Erase"), 2.4f, 1.5f};
	/** The five seconds before the drag: it leans back and the mouth opens as wide as it can. */
	static constexpr FMove DevourIn{TEXT("Devour_In"), 5.0f, 0.0f};
	/** The drag: both arms claw the floor toward itself, and the mouth slams shut as it ends. */
	static constexpr FMove DevourPull{TEXT("Devour_Pull"), 2.0f, 2.0f};
	/** It hangs down, tired, for the three seconds of its rest. */
	static constexpr FMove Spent{TEXT("Spent"), 3.0f, 0.0f};
	static constexpr FMove Roar{TEXT("Roar"), 2.5f, 0.0f};
	static constexpr FMove Death{TEXT("Death"), 4.0f, 0.0f};
	static constexpr FMove StruckFront{TEXT("Struck_Front"), 0.4f, 0.0f};
	static constexpr FMove StruckBack{TEXT("Struck_Back"), 0.4f, 0.0f};
	static constexpr FMove StruckLeft{TEXT("Struck_Left"), 0.4f, 0.0f};
	static constexpr FMove StruckRight{TEXT("Struck_Right"), 0.4f, 0.0f};

	static TArray<const FMove*> All()
	{
		return {&Idle, &TurnLeft, &TurnRight, &Wake, &Smash, &SmashRound, &Shot, &Erase, &DevourIn, &DevourPull, &Spent, &Roar, &Death,
				&StruckFront, &StruckBack, &StruckLeft, &StruckRight};
	}

	static FString ClipPath(const FMove& Move)
	{
		return FString::Printf(TEXT("%s/%s.%s"), ClipFolder, Move.Name, Move.Name);
	}

	// ----------------------------------------------------------------------
	// Bones its looks are hung on. Every one of them is a bone of the skeleton, so none needs a socket.
	// ----------------------------------------------------------------------

	/** Two bones of the lip, opposite each other: the middle between them is the middle of the mouth, wherever a movement has it. */
	static constexpr const TCHAR* LipBone = TEXT("mouth_1_1");
	static constexpr const TCHAR* LipBoneOpposite = TEXT("mouth_1_5");
	/** The hump of its back, where the second mouth tears open at a quarter of its health. */
	static constexpr const TCHAR* BackBone = TEXT("hump");
	static constexpr const TCHAR* LeftHandBone = TEXT("hand_l");
	static constexpr const TCHAR* RightHandBone = TEXT("hand_r");
	static constexpr const TCHAR* GreatEyeBone = TEXT("eye_great");
	/** Where the eyes open that it gets at six tenths of its health: on both arms, on the trunk and on the hump. */
	static constexpr const TCHAR* const NewEyeBones[] = {TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("upperarm_r"), TEXT("lowerarm_r"),
														 TEXT("trunk_2"), TEXT("trunk_3"), TEXT("hump"), TEXT("chest")};
};
