// Copyright Stephen Dubois. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;

#if !UE_BUILD_SHIPPING

/**
 * The film of the player's own bodies and looks, and the rest pose it and the editor lay against the grey figure's: DEVELOPMENT ONLY.
 * Nothing in a packaged shipping game names it.
 *
 * The bodies and what a look chooses lie under `/Game/PlayerBodies`, which git ignores: they come out of MetaHuman
 * (`tools/generate_slider_bodies.py`, `tools/generate_player_looks.py`). `CataclysmPlayerFigure::Dress` puts them on a figure.
 *
 * `-CataclysmPlayerBodies=<folder>` films them, and quits: `tools/player_body_film.py` starts it and says what the pictures are. It
 * has no automated test: it is a camera and a ruler, and its pictures and its table are its check. WHAT IT FILMS IS SAID BY ONE
 * MORE FLAG; without one of them it films nothing, says so as an error and quits:
 *
 * `-CataclysmPlayerBodiesSliders` THE SLIDERS' BODIES (`CataclysmPlayerFigure::Dress`, `tools/generate_slider_bodies.py`): seven places
 * of weight and muscle, each beside the grey figure in the same picture of the same clip, standing, running, at the top of a
 * one-handed swing and with both hands on a weapon, and a table of each (`TheSliders`).
 * `-CataclysmPlayerBodiesPeople` six people as a look makes them, in the sun and in a dark hall (`ThePeople`).
 * `-CataclysmPlayerBodiesLists` every skin tone, hair colour and eye colour on one face, in both lights (`TheLists`).
 * `-CataclysmPlayerBodiesHairs` every hairstyle on a head of each sex and every beard on a man's (`TheHairs`).
 * `-CataclysmPlayerBodiesButtons` the small pictures on the buttons of the character's screen: every face, beard and hairstyle
 * from one camera in the dark hall (`TheButtons`).
 * `-CataclysmPlayerBodiesGear` people in gear: the thinnest and the heaviest of both sexes in the whole iron set, and a man and a
 * woman in the helm alone, the chest piece alone and the boots alone (`TheGear`). `-CataclysmPlayerBodiesCondition=0.5` draws every piece
 * that well kept, 0 beaten to 1 pristine (`CataclysmPlayerFigure::ConditionFor`), and puts `_c0.5` into the pictures' names; without it 0.6.
 */
namespace CataclysmPlayerBodies
{
	/** Where `tools/generate_slider_bodies.py` and `tools/generate_player_looks.py` put them. */
	CATACLYSM_API extern const TCHAR* const Folder;

	/** What `RestPoseAgainst` found. */
	struct FRestPose
	{
		int32 Bones = 0;
		/** Bones of the mesh that the other does not have. */
		int32 Missing = 0;
		/** The joint that is not a finger's and lies farthest from the other's, and how far. */
		float FarthestCm = 0.0f;
		FName Farthest;
		float FingersCm = 0.0f;
		FName FarthestFinger;
		float MostTurnedDegrees = 0.0f;
		FName MostTurned;
	};

	/** Whether a bone is a finger's: `thumb_`, `index_`, `middle_`, `ring_` or `pinky_`. */
	CATACLYSM_API bool IsAFingerBone(FName Bone);

	/**
	 * Every bone of `Mesh`'s own rest pose against the same bone of `Like`'s, where each stands in the mesh and not against its parent.
	 * A mesh on the player's skeleton moves as the grey figure moves only when its joints are the grey figure's.
	 */
	CATACLYSM_API FRestPose RestPoseAgainst(const USkeletalMesh& Mesh, const USkeletalMesh& Like);
}

#endif // !UE_BUILD_SHIPPING
